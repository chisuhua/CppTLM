# ADR-X.18: TlmUnit 转发与方向契约

## Status

oracle 两轮（一审 2 BLOCKER → 复审判两条**均闭合**）+ critic 一轮（0 BLOCKER）；跨文件收口 V-11 / V-14 / V-15（`ADR-X.20` SU ×2、`ADR-X.21` SU）与 V-17（`ADR-X.19` SU）已于 2026-12-04 执行，V-16 已落盘，V-13（真源 15 §4.3 补步）已随本条同批执行；判据 20/20 已勾，2026-12-18 评估转已决（残余限制见 `## Status Update` 2026-12-18 条） — Accepted

> ⚠️ **状态行书写约束**（机械闸 `scripts/docs/gen_adr_index.py`）：状态源 = `## Status` 之后首个非空行，判定取该行词表命中的**最后一个** ⇒ 状态词必须放行尾；后续说明不得再出现 `Accepted`/`Proposed`/`已签发`/`已实施`/`起草中` 等词。

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: 无新增基线。**修订**（非取代）`ADR-X.20` 的 **V-25** 判据形式 + **补全** 真源 15 §4.3 关联流程缺失的「外部出向请求」一步
- **序号说明**: ⚠️ **本 ADR 复用 `X.18`**（2026-12-04 用户裁决：BlueModule 计划已遗弃，无需为其保留编号）。`ADR-X.20` 的 `## Status Update`（2026-12-03 条目）曾写「`ADR-X.18` 永久保留为未签发占位」⇒ **该保留由本 ADR 收口时的 X.20 Status Update 追加解除**（V-15）。**消歧**：本文件之前所有文中出现的「`ADR-X.18`」指代 **BlueModule 占位**（该 ADR **从未签发**，其计划文件 `.rddf/plans/20261201-blueprint-module-unification.md` 已删除）；自本文件起「`X.18`」指**本 ADR**。历史陈述（`ADR-X.19:14`、`ADR-X.20:19/136/282/319`、doc16:47）按 append-only 纪律**不改写**，靠本段消歧
- **关联 change**: `cpptlm-tlm-unit-poc`（**已实施并归档** 2026-12-05 · `openspec/changes/archive/2026-12-05-cpptlm-tlm-unit-poc/`；本 ADR 为其 P0 节前置，D2/D3/D3b 已落地）
- **AC 映射**: V-1~V-19 + V-8b（V-18/V-19 为对齐审查新增） 为前瞻判据；立项后回填 change AC 编号（对应 doc17 的 P-0.1~P-0.4 / P-0.5 的打标部分 / P-4.3 / P-5.4 / P-5.4b / P-5.5 / P-6.1。⚠️ **doc17 的 P-4.5（二次 PortPair 绑定 fail-loud）不在本 ADR 范围** —— 其依据是 ADR-X.15 决策 2b + include/core/simple_port.hh:38，属装配面，归 ADR-X.21 族）。⚠️ doc17 的 **P-0.5（`cmd` 保全）不在本 ADR 裁决范围**（见 D1 范围句），由 PoC change 承接
- **审稿报告**: `.rddf/reviews/ADR-X.18.md`

---

## Context（背景与问题）

### 事实基础（全部读码实测，非推断）

| # | 事实 | 位置 |
|:--:|---|---|
| F-1 | `TlmUnit` **无任何端口成员**；`sendRequest`/`lastResponse` 是探针式 virtual（基类空实现） | `include/core/tlm_unit.hh:49-53` |
| F-2 | codec 现有 5 个入口，**出向只有响应**：`decode_external_request`/`decode_external_response`/`encode_shell_request`/`**encode_external_response**`/`ShellOutstanding::complete_from_leaf` | `include/core/tlm_unit_codec.hh:61/89/109/174/140` |
| F-3 | **关联流程只有五步**（外部入/壳内出/叶子出/壳内入/外部出**(响应)**）——**无「外部出（请求）」**。⚠️ 该流程图在**真源 15 §4.3**，不在 `ADR-X.20`（后者 Decision 用 D1~D9，无编号小节） | `docs/architecture/15-tlm-unit-architecture.md:197-222` |
| F-4 | `Packet` 已有方向域 `PacketType{PKT_REQ,PKT_RESP,PKT_STREAM_DATA,PKT_CREDIT_RETURN}`（`:24-28`）+ `isRequest()/isResponse()`（`:65-66`） | `include/core/packet.hh` |
| F-5 | ⚠️ `Packet::reset()` 置 `cmd = CMD_INVALID`（`:250`）且 `type = **PKT_REQ**`（`:251`）；`PacketPool` **复用**包 ⇒ 未显式设方向的包默认长得像请求 | `include/core/packet.hh:249-251`；`include/core/ext/packet_pool.hh:77-90` |
| F-6 | ⚠️ 两个边界解码函数**均不校验方向**：`decode_external_response` 只查 payload 非空 / `handle != 0` / `validate_block` / `classify_handle` | `include/core/tlm_unit_codec.hh:89-104` |
| F-7 | `ShellOutstanding` = **单个** `std::optional<TxnBlock> slot_`；`begin()` 见已有槽即抛（A-30） | `include/core/tlm_unit_codec.hh:128-134,170` |
| F-8 | ⚠️ `complete_from_leaf` 的 **throw 发生在 `slot_.reset()` 之前** ⇒ 回声违例后槽**保持占用**（卡死语义，非泄漏） | `include/core/tlm_unit_codec.hh:147-162`（reset 在 `:162`） |
| F-9 | V-25 现文：「壳内 ChStream 跳 Phase 1~4 **同时最多 1 笔在途** ⇒ 壳同时持有**多笔 outstanding** ⇒ fail-loud」；同条 D2:79 另明文「**外部 Packet 跳不受此限**」 | `docs/adr/ADR-X.20-….md:275`、`:79`；真源 15:195 |
| F-10 | 跨边界 deep copy 已具备且**复制 `cmd` 与 `type`**（`packet_clone.cc:15/16`），payload 含全部 extension 的 `clone/copy_from`（`:29-38`） | `src/core/packet_clone.cc` |
| F-11 | `ADR-X.21` D4 定 Packet 平面为**同步投递**（`SimplePort::send` 直调对端 `recv`，`delay_cycles` 不参与）⇒ 成环即无界递归 | `include/core/simple_port.hh:57-63` |
| F-12 | 仓内**无转发型 ChStream 叶子**：`CrossbarTLM` 无 `req_out`（就地自应答）；`ArbiterTLM` 有 `req_out` 但 `MultiPortStreamAdapter::tick()` **只 flush `resp_out`** | `include/tlm_legacy/crossbar_tlm.hh:55,106-132`；`include/framework/multi_port_stream_adapter.hh:56-66` |
| ⭐ F-13 | **Packet 平面无任何 `PKT_RESP` 赋值**：全仓 `PKT_RESP` 只出现在 **ChStream 适配层**（`stream_adapter.hh:136,227`、`dual_port_stream_adapter.hh:171`、`bidirectional_port_adapter.hh:130`、`cep/cohif_direction_traits.hh:37`）；`encode_external_response` 只 `replace_txn_block`、**不动 `type`** ⇒ 经 `clone_for_split` 出的响应**继承请求的 `PKT_REQ`**。现有 45 case 靠测试**手工打标 8 处**掩盖了这一点 | `include/core/tlm_unit_codec.hh:174-177`；`test/test_tlm_unit_kernel.cc:264` 等 |

### 问题

要构造多单元拓扑（发起→透传→接收，doc17 核心诉求）：F-2/F-3 使**转发无法表达**（H-1），F-6/F-5/F-13 使**方向既可静默穿透、又无处可取**（H-2），F-7 使中间单元**结构上装不下**（H-3）；而 F-9 的 V-25 现文与任何多通道方案**字面冲突**。

---

## Decision（决策）

**D1 — 方向由既有 `Packet::type` 承载；⛔ 不给 `TxnBlock` 加字段。**
`TxnBlock` 管**身份**、`Packet::type` 管**方向**、`CmdType` 管**读写**，三域正交。⚠️ **范围限定**：本条是**载体分配**裁决，⛔ 不裁「读写域的出向保全机制」—— 后者属 doc17 P-0.5 / PoC change；且 D4 的槽结构**不以携带 `cmd` 为前提**（保全可走 clone 继承 + 应答方打标两条路径）。理由：F-4 字段已存在、F-10 已被 deep copy 保全、`TxnBlock` 字段集已入 `openspec/specs/tlm-unit-kernel/spec.md`（加字段须动 X.20 + spec + 全族 Bundle 映射表 V-15）。⚠️ 壳内 Bundle 跳的方向由 **Bundle 类型**表达（`CacheReqBundle` vs `CacheRespBundle`），同样不需字段。

**D2 — 边界双向校验方向；违例 fail-loud。**
`decode_external_request` SHALL 先断 `pkt->isRequest()`；`decode_external_response` SHALL 先断 `pkt->isResponse()`。违例 ⇒ `TlmUnitBoundaryError(unit_name, "...type=<名>...")`，消息 SHALL 含**单元装配路径**与**实际 type 值**。断言 SHALL 排在 payload 非空检查**之后**、`validate_block` **之前**（先拒方向再判身份，避免方向错的包推进水位）。⚠️ **本条的成立以 D3b 为前提**：出向响应不打标 ⇒ 合法响应会被本条误拒（F-13）⇒ 二者必须同批实施，⛔ 不得先上 D2 再补 D3b。

⚠️ **另两类 `PacketType` 的处置（对齐 `ADR-X.16` 与 `include/ext/credit_stream.hh`）**：`PacketType` 实有 **4 值**，且 `PKT_CREDIT_RETURN` 确实流经 `MasterPort`/`SlavePort`（`include/core/master_port.hh:29,61` 的 `isCredit()` 分支、`slave_port.hh:18`）—— 正是 X.21 D2 指定的 `TlmUnitPacketPort` 基类。⇒ 二者到达 `TlmUnit` 边界时 SHALL 报 **「非事务类型包（type=<名>）」**，⛔ 不得落入「请求缺失 payload」那条**误导性**消息：`packet.hh:245` 的 `if (payload && !isCredit())` 说明 credit 包**本就有意不带 payload** ⇒ 先查 payload 会把「包类型不对」误诊成「包是空的」。⇒ 校验顺序 SHALL 为：**payload 存在性 → 方向类别（四值分派）→ 身份**。理由与重新考虑条件见「范围排除与取舍记录」E-4。

**D3 — 新增第 6 条 codec 路径：外部出向请求。**
`encode_external_request(Packet& pkt, const TxnBlock& block)`：置 `pkt.type = PKT_REQ` + `replace_txn_block` + SHALL `validate_block`。⇒ 补全 F-3 缺的一步。⛔ 与 `encode_external_response` **不得合并成一个带 bool 参数的函数**（响应带回声义务、请求带分配义务，合并诱使传错）。
**D3b — 出向响应必须打标 `PKT_RESP`（对既有函数的行为补全，本 ADR 显式授权）。**
`encode_external_response` SHALL 置 `pkt.type = PKT_RESP`。⇒ 这不是新增函数而是**补全 `tlm_unit_codec.hh:174-177` 的现有行为**；缺它则 F-13 的继承链使响应带 `PKT_REQ` 出壳 ⇒ D2 把合法响应全判为违例。⚠️ D3 只在 **intake 侧**设防、出向不校验传入包原 type（`encode_external_request` 无条件打标）——**这是有意的**：出向打标是幂等的规范化，⛔ 后人不得「顺手」给它加前置校验。

**D4 — `ShellOutstanding` 按**配对通道**分槽 + 每通道状态机 + 保留回声比对。**
由单 `optional` 改为两槽：`REQ`（E1 arm / E2 或 E4 解）、`RSP`（E3 arm / E4 解）。⚠️ 两槽都在**同一条壳↔叶跳**上。每槽态 ∈ {`idle`, `awaiting(H)`}。

⭐ **回声比对（V-3c）SHALL 全数保留**：每通道各自单在途 ⇒ 期望 handle 独立已知 ⇒ `handle ∈ {0, expected}`（0 = 叶子漏写 ⇒ 由壳覆写）且 `sibling_index == expected.sibling_index`。⇒ 三条违例是**增量、不是替代**；⛔ 删回声比对即让 `awaiting(H)` 收到 `H′` 静默通过。

| 事件 | 违例前置（⇒ throw） | 动作 | 迁移 |
|---|---|---|---|
| **E1** 壳→叶下发请求 | `REQ != idle`（同通道第二笔） | `encode_shell_request` | `REQ: idle → awaiting(H)` |
| **E2** 叶→壳回交**转发请求**（`CacheReqBundle`） | `REQ != awaiting`；或回声不符；或 **`RSP` 是唯一 awaiting 通道**（腿错） | `encode_external_request` | `REQ: awaiting → idle` |
| **E3** 壳→叶上交下游响应 | `RSP != idle`；或 `decode_external_response` 拒（方向/孤儿） | 交给叶子 | `RSP: idle → awaiting(H)` |
| **E4** 叶→壳回交**响应**（`CacheRespBundle`） | **当前配对周期内**无任一通道处于 `awaiting`（含「`RSP` 未 arm 且 `REQ` 已解」的时序倒置）；或**回声不匹配任何 awaiting 通道**；或**回声为 0 且两条通道同时 `awaiting`**（歧义） | `encode_external_response` + **D3b 打标** | 回声匹配上的那条 `awaiting → idle` |
| **E5** 外部响应发出 | — | 同 E4 出向半 | 无（E4 已复位） |

⭐ **腿选择规则（已按复审结论从「最近 arm」改为「回声驱动」）**：
- `CacheReqBundle` 回交 ⇒ **恒解 `REQ`**（`RSP` 不承载请求，无歧义）；
- `CacheRespBundle` 回交 ⇒ 解**回声 handle 与之匹配的那条 `awaiting` 通道**（handle 全局唯一 ⇒ **至多一条**匹配）；**两条都不匹配 ⇒ fail-loud**；
- 回声为 **0**（叶子漏写）⇒ 仅当**恰有一条**通道处于 `awaiting` 时可按 X.20 的覆写语义解它；**两条同时 `awaiting` ⇒ fail-loud（歧义）**。
⛔ **禁止任何按时间序 / 最近 arm / 到达顺序的猜测式选择** —— 初稿写的「解最近 arm 且未解的通道」在合法交错下会**假阳性抛**：`RSP` arm(txn1) → `E1` arm `REQ`(txn2) → 叶先回交 txn1 响应 → 按 recency 解到 `REQ`(txn2) → 回声不符 ⇒ 抛（明明是可用的合法交错）。回声驱动消除该误选，且因 handle 全局唯一**不损失可证伪性**。
⛔ 「时序倒置」谓词是**当前周期**的，⛔ 不得写成「历史上从未 awaiting 过」（那会在首笔完成后永久失效）。

⭐ **端点（发起方 A）的 arm/解触发**（补齐轨迹 ①/⑧ 的表内锚点）：`REQ` 的 arm 触发 = **E1**（作为转发者收到外部请求）**或 B-3 的 ingress / D3 出向路径**（作为发起方自己产生请求）；发起方的**外部入向响应解 `REQ`** 属**外部平面配对**（靠 `TxnBlock.handle` 查 `TransactionTracker`，X.20 D2:79「外部 Packet 跳不受单 outstanding 限制」），**不经 E1~E4 的壳↔叶通道事件** ⇒ V-9 逐事件验证时，端点这两步 SHALL 按 tracker 配对判定，⛔ 不得套用壳↔叶的腿选择规则。

⭐ **A→M→C→M→A 快乐路径 8 步的通道轨迹**：
`①A: leaf 产请求 → REQ_A arm(H) → 发出` ｜ `②M: E1 → REQ_M arm(H)` ｜ `③M: E2 回声 H → REQ_M idle → encode_external_request 发下游` ｜ `④C: E1 → REQ_C arm(H)` ｜ `⑤C: E4(RCacheResp, REQ_C 腿合法) 回声 H → encode_external_response + **置 PKT_RESP** → REQ_C idle` ｜ `⑥M: E3 isResponse ✓ → RSP_M arm(H)` ｜ `⑦M: E4 回声 H → RSP_M idle → 发回上游` ｜ `⑧A: decode_external_response 通过 → REQ_A idle，闭环`。

**D5 — V-25 判据形式收敛为「同一配对通道」。**
判据改为：**同一配对通道**上同时持有多笔 ⇒ fail-loud（⇒ V-3c 不退化为恒真）。F-9 现文「壳同时持有多笔 outstanding」按字面会判 D4 双通道**违规**，而非其意图（意图 = 防同一通道多笔在途导致循环论证）。⛔ X.20 正文不改，收口追加 `## Status Update` 登记（V-11）。

**D6 — 转发者对身份的禁令。**
转发单元 SHALL 原样透传，具体：① ⛔ 不得改写 **`TxnBlock` 除 `handle` 外的全部 7 字段**（`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`；`handle` 由 I2 另保）——I5 的转发侧推论：这些字段由**上游的父**写，转发者非父；② SHALL 仍调 `validate_block`（**校验但不修正**，⛔ 不得把非法值就地改合法）；③ ⛔ 不得为转发的请求另分新 handle。

**D7 — 范围：只裁「转发 + 方向」。**
⛔ 不裁：单元**自发**事务（cache 驱逐 / writeback 这类无入向请求对应的发起 ⇒ `parent` 取 0 还是被驱逐请求 handle？`completion` 谁写？）—— 与 P2 聚合 / P3 拆分耦合，**独立立项**（doc17 §9 R10）—— ⚠ 该项已由 `ADR-X.25` D25-7 **扩展**为**支持自发事务与完成归属/账本协议**（per `ADR-X.25` D25-3 / D25-7）⇒ 现行口径以 `ADR-X.25` 为准（本文侧仍为**残余限制**，见 2026-12-18 SU）。⛔ 不引入 `SenderState` 等价物（第二套关联机制，违反 X.20 唯一真源）。⛔ 不改 Packet 平面同步投递语义（X.21 D4）。⛔ **原不放开外部跳多笔并发** —— ⚠ 该项已由 `ADR-X.25` D25-3 / 2026-12-20 SU ④ **扩展**为 **TlmUnit↔TlmUnit Packet 链路允许 N outstanding**（单 outstanding 仅保留于壳内 ChStream 配对通道；D4 单通道单在途不变）⇒ 现行口径以 `ADR-X.25` 为准。

**D8 — `send` 返回 false 的语义在本边界上被收窄为「不可投递」，⛔ 不含「背压/稍后重试」。**
⚠️ 本仓现存**两套互相冲突的 false 语义**：① `SimplePort::send` 的 false = **无绑定/不可投递**（`include/core/simple_port.hh:57-63`，`pair == nullptr` 时返 false）；② `CreditStream::send` 的 false = **信用耗尽**（`include/ext/credit_stream.hh:16-23`，`current_credit > 0` 才扣减并返 true）—— 后者是**合法流控信号，不是缺陷**。
⇒ 裁决：**在 `TlmUnit` 边界上，`send == false` 只有「不可投递」一种含义** ⇒ X.21 D6 与本文 B-6 的「抛 + 释放槽」仅对前者成立。⛔ **若将来某 `TlmUnit` 出向路径改用信用式流控（或任何以 false 表达「忙」的实现），必须先扩本文** —— 否则 B-6 会把正常流控判成硬错误，把一个可恢复的等待变成 `TlmUnitBoundaryError`。
⇒ 佐证本仓已有第三种做法：`RouterTLM` 的信用耗尽走的是**排队 + `note_credit_stall` 观测**（`src/tlm/router_tlm.cc:510-520`），⛔ 不是 `send` 返回 false ⇒ 本裁决与既有主流做法一致。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. `Packet::type` 承载方向 + 新增出向请求路径 + 出向响应打标 + 按配对通道分槽（带状态机，保留回声）** | ✅ **采用** | 零新增字段（D1）、补 F-3 缺步（D3/D3b）、保住 V-3c 可证伪性（D4）；既有 5 条 codec 签名不变 ⇒ P1 的 45 case 不回归 |
| **B. 给 `TxnBlock` 加 `direction` 位** | ❌ 不采用 | 字段集已入 main spec（V-15）⇒ 加字段需改 X.20 + spec + 全部 Cache 族 Bundle 映射 + 唯一转换对；且 F-4 显示方向域本已存在 ⇒ **同一事实两套真源** |
| **C. 方向由**端口角色/端口名**承载** | ❌ 不采用 | ⚠️ 本选项**可行**（实测：`MasterPort::sendReq`/`recv→recvResp` `master_port.hh:41-52`、`SlavePort::recvReq`/`sendResp` `slave_port.hh:47-52` 确实按角色区分方向）—— 本文初稿曾以「SimplePort 无方向语义」否决，**该论据错误，已更正**。真正的否决理由是两条：① 与 `Packet::type` 构成**同一事实两套真源**（与否掉 B 的是同一把尺）；② `ADR-X.21` **D7b** 明文把 `TlmUnit` exposed 端口**路由出**四后缀命名规则 ⇒ 靠端口名后缀派生方向会与 D7b 直接冲突 |
| **D. 转发复用 `encode_shell_request`（把下游当自己的叶子）** | ❌ 不采用 | 跨 `TlmUnit` 边界退化成 Bundle 出壳 ⇒ 违反真源 15 §3.2 硬约束「Bundle 不出 `TlmUnit` 边界」 |
| **E. 引入 `SenderState` 式状态栈做回程路由** | ❌ 不采用 | = 第二套事务关联机制。⚠️ gem5 用栈是因它无全局 handle；我们有（X.20 V-17⑤）⇒ 不需要。其**契约**（响应须带回发起方状态）由 D4 通道槽 + doc17 P-5.5 承接 |
| **F. 允许转发单元多笔并行在途（直接上 map）** | ❌ 不采用 | 拆掉「期望 handle 独立已知」前提 ⇒ **V-3c** 退化为恒真，正是 V-25 防的失败模式。升级为表属 Phase 5（X.20 D2:79）；同条明文「外部 Packet 跳不受此限」是**另一条路径**，不由本 ADR 放开 |

---

## Consequences（后果 / 代价）

### 正面
- 多单元拓扑**首次可表达**：D3/D3b/D4 使「发起→透传→接收」成为受契约约束的形态。
- 堵住两类静默失效：F-5/F-6 的方向穿透、F-13 的「响应无向可取」。
- **可证伪性被正确定义**：D4 明确「通道+状态是增量、回声比对仍是主判据」，比 doc17 初稿的措辞更强（后者被本文收紧；转写失误的完整经过见 `.rddf/reviews/ADR-X.18.md` §二 BLOCKER-1）。
- 纯加法 + **一处既有函数行为补全**（D3b）⇒ 既有契约与 4 冻结头不受影响。
- V-25 与实现重新对齐。

### 负面 / 代价
- `ShellOutstanding` 从「有/无」变成「通道 × 状态」，迁移表是必须维护的复杂度。缓解：2 通道 × 2 态 = 4 可枚举态，非法组合**必须**报错。
- ⚠️ **D2 + D3b 必须同批落地**：只上 D2 会让合法响应全红（F-13）。这是一条**实施顺序硬约束**，不是可选优化。
- D3b 改变 `encode_external_response` 的既有行为 ⇒ 任何**依赖它不设 type** 的调用点会改判。实测：现有调用点全在测试内且**已手工打标**（F-13）⇒ 影响面 = 0，但需 V-12 兜底。
- 仍不支持多笔并行 ⇒ 流水化叶子（CEP MSHR 类）**依旧禁止包壳**。
- D6 的禁令是契约约束：codec 入口能强制 `validate_block`，⛔ 挡不住业务代码绕过 codec 直改 Bundle ⇒ 依赖 V-6 变异 + code review。
- 跨文件依赖增多（**统一口径**）：`ADR-X.20` SU ⇒ V-25 判据形式（**V-11**）· 真源 15 §4.3 补「外部出（请求）」一步（**V-13**）· `ADR-X.21` SU ⇒ 装配期环检测义务（**V-14**）· `ADR-X.20` SU ⇒ 解除 X.18 编号保留（**V-15**）· doc16 §1.4 序号消歧（**V-16**，非 SU）· `ADR-X.19` SU ⇒ 序号陈述更正（**V-17**）。
- `cmd` 出向保全仍缺口：**应答方从 `acquire()` 新起包的路径丢 `cmd`**（F-5 `:250`），但 **clone 路径继承**（F-10 `:15`）⇒ 不是「响应一律丢读写信息」，是**分路径**。归 doc17 P-0.5 / PoC change，本 ADR 不裁决。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | D4 的通道分槽仍可能让 V-3c 退化恒真 | doc17 P-5.4 / P-5.4b + 本文 V-8/V-9 实测；测出恒真 ⇒ **D4 作废回炉**，不改判据 |
| R2 | 拓扑成环 + F-11 同步投递 ⇒ 递归至栈溢出（非 fail-loud） | B-1 + V-14（把义务落到 X.21 的 SU，不再悬空） |
| R3 | 实施者把两个 encode 合并成带 bool 的函数 | D3 明文禁止 + V-2 符号检查 |
| R4 | 先上 D2 后补 D3b ⇒ 快乐路径全红、被误读为「PoC 发现拓扑不通」 | D2 末段硬约束 + V-3 正例先跑 |
| R5 | 漏追加 X.20 / X.21 的 Status Update ⇒ 新旧说法并存 | V-11 / V-14 / V-15 / V-16 全为**收口判据**（未做即不算完成） |

### 回滚路径
新增函数（`encode_external_request`）+ `ShellOutstanding` 内部结构改造 + **一处既有函数行为补全**（`encode_external_response` 置 `PKT_RESP`）+ 两处断言。⛔ 不改 `TxnBlock`、不改 Bundle 结构体、不改任何既有签名 ⇒ 单 revert 回现状。⚠️ 例外：**Status Update 类是 append-only 文本义务**（**V-11 / V-14 / V-15 / V-17** 四处 SU；V-13/V-16 是真源正文同步，非 SU），回滚时需在对应 SU 内标注失效，不能靠删提交撤销。

---

## 边界情况处置

| # | 情形 | 处置 | 落点 |
|---|---|---|---|
| **B-1** | 拓扑**成环** | F-11 同步投递 ⇒ 无界递归 ⇒ **栈溢出，不可诊断**。⇒ 装配期 SHALL 对 `TlmUnit` 出向图做**环检测**，命中 ⇒ 硬错误。⚠️ 现状无实现，且 `ADR-X.21` 全文**无环检测义务**（实测 `grep -cE '环检测\|环路\|成环'` = 0）⇒ 光说「落 D2 change」会悬空。⇒ 本 ADR 以 **V-14** 把该义务**登记进 X.21 的 Status Update**（复用 V-11 模式），使 D2 立项时必然带上。**过渡纪律**：D2 落地前，PoC 拓扑（3 单元手工接线）**SHALL 经人工确认无环**并记入审稿报告。⛔ 不在本 ADR 引入运行时 `hop_count` 阈值守卫（理由见「范围排除与取舍记录」E-1） | V-14 |
| **B-2** | **嵌套壳**跨层转发 | handle 逐位不变、无需翻译 —— 已由 `ADR-X.20` **V-5**（`:255`）与 **V-17⑤**（`:267`）定死，本文不重复裁决；错误定位靠 `unitName()` 的 `get_parent()` 链（A-18③ 已验） | V-9 |
| **B-3** | ingress 单元同时是转发者 | ingress 自动分配 ⇒ 它就是父。SHALL 走 D3 出向请求路径，handle 记入 `REQ` 通道；⛔ 转发时不得二次分配（D6③） | V-5 |
| **B-4** | 转发的块带 `completion = REASSEMBLE/AGGREGATE` | 该值由**上游的父**写、对本转发者无意义 ⇒ 原样透传（D6①），⛔ 不得因「我不聚合」改成 `NONE`；`validate_block` 仍拒 `NONE + sibling_total>1`。⭐ **取证方式**：P1 阶段该值**无真实生产者**（P2/P3 未实施）⇒ 由**合成 fixture** 构造合法块（`REASSEMBLE ∧ sibling_total=2 ∧ sibling_index∈{0,1}`，满足 X.20 V-13 合法性矩阵）验证本条；真实生产者落地后转端到端回归。⛔ 不因「当前无生产者」而删本条 | V-6 |
| **B-5** | 一个壳 **2 个外部入向端口**共享同一下游（汇聚） | 同一 handle 从两入向到达 ⇒ 回程端口歧义。⇒ 本 ADR **原始**只承诺单入向转发；多入向的通道模型留 D2/P2 —— ⚠ 该承诺已由 `ADR-X.25` D25-7 **扩展**为**允许任意多 Target 端口**（回程/冲突按 `ADR-X.25` D25-3）⇒ 现行多入向口径以 `ADR-X.25` 为准（本文侧仍为**残余限制**，见 2026-12-18 SU）。⛔ 实现不得静默按单入向假设编码 | V-12 |
| **B-6** | 转发出向 `send` 失败（X.21 D6 抛） | 抛前 SHALL 释放已占通道槽回 `idle`（否则后续永久 fail-loud = 卡死，F-8）。⚠️ 与「**回声违例**后槽保持占用」**刻意不同**：send 失败 = 本笔作废、通道可复用；回声违例 = 配对已不可信，⛔ 不得自动复位（fail-loud 即终态，需上层显式 `reset()`） | V-7 |
| **B-7** | 响应先到 / **重复响应** | 先到 ⇒ E4 在「当前周期无 `awaiting`」上抛；重复响应 ⇒ 第一次已复位，第二次落入 `idle` ⇒ 抛 | V-8 |

---

## Verification（可勾选验收判据，前瞻）

- [x] **V-1**（D1）：`TxnBlock` 8 字段零变化、Cache 族 Bundle 零 diff；方向判定读 `Packet::type`，⛔ 不读新字段
- [x] **V-2**（D3）：`tlm_unit::encode_external_request` 存在且独立；⛔ 仓内不出现 `encode_external_packet(..., bool)` 式合并签名
- [x] **V-3**（D2/D3b 正向）：`PKT_REQ` 进 `decode_external_request` 不抛；经 `encode_external_response` 出壳的包 **`type == PKT_RESP`** 且能进 `decode_external_response` 不抛（⇒ **D2 与 D3b 同批才可绿**，缺一即红）
- [x] **V-4**（D2 反向，可证伪）：`PKT_REQ` 包送进 `decode_external_response` ⇒ `TlmUnitBoundaryError`，消息**含单元装配路径 + 实际 type 名**。⚠️ 变异：删 D2 断言 ⇒ 本条必红
- [x] **V-5**（D3/B-3）：ingress 分配的 handle 与其出向请求 handle 相同；单链路内 `allocate_handle()` 调用次数 == **1**
- [x] **V-6**（D6/B-4）：转发前后 **`TxnBlock` 除 `handle` 外 7 字段逐位相等**；合成 `completion=REASSEMBLE, sibling_total=2` 的合法块 ⇒ 原样透传不重置；构造非法 `completion` ⇒ **抛**（证明「校验但不修正」）
- [x] **V-7**（B-6）：出向 `send` 失败 ⇒ 抛 **且**该通道回 `idle`，后续事务可继续 + `PacketPool::current_usage()` 归零
- [x] **V-8**（D4/B-7）：① 同通道第二笔 ⇒ 抛；② 无通道 `awaiting` 时的回交 ⇒ 抛；③ 同 handle 重复响应 ⇒ 第二次抛；④ ⭐ **`REQ == awaiting(H)` 时叶回交 `handle = H′`（≠H, ≠0）⇒ 抛**（证明回声比对未被删）；⑤ ⭐ **`CacheRespBundle` 在 `REQ == awaiting` 且 `RSP == idle` 且本单元为终端应答方 ⇒ 不抛；若本单元已 E2 解过 `REQ` ⇒ 抛**（腿错与时序倒置的可分性）
- [x] ⭐ **V-8b**（D4 腿选择 · 复审新增）：**双通道同时 awaiting 的合法交错** —— `RSP awaiting(H1)` + `REQ awaiting(H2)` 时叶回交 `CacheRespBundle(handle=H1)` ⇒ SHALL 解 **RSP** 且**不抛**；回交 `handle=H2` ⇒ 解 REQ；回交 **`handle=0`**（叶漏写）⇒ **抛（歧义）**；回交 `handle=H3`（都不匹配）⇒ 抛。⚠️ 本条专防「按最近 arm 猜腿」的假阳性回潮 —— 变异：把腿选择改回 recency ⇒ 第一例必红
- [x] **V-9**（D4/B-2）：按迁移表**逐事件**验证 8 步快乐路径通道状态轨迹（§D4 末）与终态全 `idle`；嵌套壳下 handle 仍逐位不变
- [x] **V-10**（D4 完备性 · **机制点名**）：以**穷举驱动测试**覆盖 `E1~E5 × {idle,awaiting} × {请求腿,响应腿}` 全组合（20 例）；⛔ 不得存在「无处置」组合。⚠️ **E5 在该展开下恒为 no-op**（它是 E4 的出向半，不独立改状态）⇒ 按 no-op 断言，⛔ 不得据此判表不完备。⛔ 本条**不是**人工表审 |
- [x] **V-11**（D5 收口）：`ADR-X.20` 已追加 `## Status Update` 登记 V-25 判据形式的限定关系（**未追加 ⇒ 本 ADR 不算完成**）
- [x] **V-12**（零回归 + B-5 划界）：P1 既有 `[tlm_unit]` 全绿（**计数以实跑为准**：`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` ⇒ 当前 45 cases / 721 assertions；⛔ 本 ADR **不固化精确值** —— 归档报告记的 715 已因 `0044af64` 新增断言而漂移，固化即静默腐化）；`--list-types` 与基线逐行一致；4 冻结头零 diff；本 ADR **原始**不承诺多入向汇聚 ⇒ 实现若引入 SHALL 先扩本文 —— ⚠️ 该承诺已由 `ADR-X.25` D25-7 **扩展**为允许任意多 Target 端口（回程/冲突按 `ADR-X.25` D25-3），现行多入向口径以 `ADR-X.25` 为准（本文侧仍为**残余限制**，见 2026-12-18 SU）
- [x] **V-13**（真源同步）：真源 15 §4.3 关联流程图已补「**外部出（请求）**」一步，§7 阶段表与状态行与本 ADR 一致
- [x] **V-14**（B-1）：`ADR-X.21` 已追加 `## Status Update` 登记「`TlmUnit` 出向图装配期环检测 ⇒ 硬错误」义务 ⇒ 使 D2 change 立项必然带上；且 PoC 审稿报告已记人工无环确认（**未追加 ⇒ 本 ADR 不算完成**）。⚠️ 走 SU 而非改 X.21 正文的理由：X.21 评审轮已闭环（oracle 2 + critic 1，0 BLOCKER），改正文 = 重开已审定内容；其 SU 段已存在可承载
- [x] **V-15**（序号收口）：`ADR-X.20` 已追加 `## Status Update` 解除「`ADR-X.18` 永久保留为未签发占位」，并登记本 ADR 的消歧段
- [x] **V-18**（D2 / E-4）：`type == PKT_CREDIT_RETURN` 或 `PKT_STREAM_DATA` 的包到达 `decode_external_request` / `decode_external_response` ⇒ SHALL 抛且消息含 **「非事务类型包」**，⛔ 不得是「缺失 payload」类误导消息。⚠️ 构造用例：**不带 payload** 的 credit 包 ⇒ 断言消息分类正确（若报「缺失 payload」= 诊断根因错 = 本条红）
- [x] **V-19**（D8 · `send` false 语义收窄）：`TlmUnit` 出向 `send` 返 false ⇒ 抛 + 释放槽；且实现 SHALL 不含任何「false 表示稍后可重试」的路径。⚠️ 若引入信用式流控出向 ⇒ SHALL 先扩本文，⛔ 不得直接复用 `CreditStream::send`（`include/ext/credit_stream.hh:16-23`）的 false 语义
- [x] **V-17**（序号收口 · critic 轮新增）：`ADR-X.19` 已追加 `## Status Update` 更正其 `:14`「`ADR-X.18` 为已被取代的 BlueModule 计划保留」与 `:100`「`ADR-X.18` 未签发」两条陈述 —— X.19 处于 **Proposed** 且下游正在规划 Legacy 清退，⚠️ 不更正即成为**读者会直接引用的错误陈述**。⛔ 若裁定不给 X.19 补 SU，则 MUST 在本文 Metadata 写明不补的理由，⛔ 不得默认忽略
- [x] **V-16**（真源同步）：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §1.4 已加一句消歧（原 `ADR-X.18` = BlueModule 占位；现 `X.18` = 本 ADR），历史陈述**不改写**

---

## 范围排除与取舍记录

> 本节登记**本文主动不做**的事项及其取舍理由 —— 属范围裁决，不是过程日志。缺了它，后续读者会以为「守卫考虑过但被漏掉」而重复提案，或误读「未提及 = 允许」。

**E-1 · 不引入运行时深度守卫（`hop_count` 阈值）来防 B-1 的环**

| 项 | 内容 |
|---|---|
| 备选方案 | `Packet::hop_count`（`include/core/packet.hh:59`）现成、且被 `clone_for_split()` 复制（`src/core/packet_clone.cc:21`）⇒ 转发前判「跳数 > N ⇒ throw」，看似零成本、不必等 D2 |
| **不采纳理由** | ① **阈值语义与 B-2 嵌套壳深度纠缠**：合法的深拓扑与非法的环在「跳数」这一维度上**不可区分** ⇒ 选 N 本身即需独立裁决，塞进本文会让 D5 的裁决面失焦；② 它防的是「崩溃不可诊断」，而 PoC 期拓扑是 **3 单元手工接线 + 人工 review** ⇒ 风险暴露面小；③ B-1 的真实缺陷是「要求悬空、不可验证」，**V-14 一句话即可闭合**，不需要新机制 |
| **替代（已采纳）** | 装配期对 `TlmUnit` 出向图做**环检测** ⇒ 硬错误（B-1 + V-14，义务登记进 `ADR-X.21` 的 SU）+ D2 前的人工无环确认 |
| ⚠️ **重新考虑的条件** | 一旦拓扑装配**开放给用户自写 JSON**（不再是 PoC 手工接线）⇒「人工确认无环」不再可执行 ⇒ 深度守卫 SHALL 立即独立立项重议 |

**E-2 · 原不裁「单元自发事务」**（见 D7）：`parent` / `completion` 在无入向请求对应的发起下如何取值 —— 与 P2 聚合、P3 拆分耦合（doc17 §9 R10 同登记）⇒ 原判为需**后续独立 ADR** —— ⚠️ 该项已由 `ADR-X.25` D25-7 **扩展**为**支持自发事务与完成归属/账本协议**（按 `ADR-X.25` D25-3 / D25-7）⇒ 现行口径以 `ADR-X.25` 为准（本文侧仍为**残余限制**，见 2026-12-18 SU）。⚠️ 本文 B-4 只裁「转发者不得改写上游已写入的值」，⛔ **不**裁「谁有权首次写入自发事务的身份」—— 两者是不同问题，勿混。

**E-4 · 不为 `PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 定义边界语义**：它们属**链路/流控平面**（credit 归还、流数据），不携带 `TxnBlock`、不是事务。⇒ 本文只裁「到达即按非事务类型 fail-loud 并给出**正确根因消息**」（D2 末段），⛔ 不裁「credit 如何跨 `TlmUnit` 传播」——那属 `ADR-X.16` 族与 NoC 侧，混进本 ADR 会让 D1 的「三域正交」变成四域。**重新考虑的条件**：若将来要求 credit 归还也过 `TlmUnit` 边界（例如把流控纳入单元账本），须新开 ADR。

**E-3 · 原不承诺多入向汇聚**（见 B-5）：单入向是本文全部通道/回程论证的**成立前提** ⇒ 实现若引入第 2 个外部入向端口 SHALL 先扩本文 —— ⚠️ 该承诺已由 `ADR-X.25` D25-7 **扩展**为**允许任意多 Target 端口**（回程/冲突按 `ADR-X.25` D25-3）⇒ 现行多入向口径以 `ADR-X.25` 为准；**本文侧的「先扩本文 / 后续 ADR」义务已由该扩展履行**（本文侧仍为**残余限制**，见 2026-12-18 SU）。⚠️ **机判落点**：本文**不**为此新增 V 判据（PoC 阶段无多入向拓扑），改由 PoC change 的义务承载，形式为「壳绑定第 2 个外部入向端口 ⇒ fail-loud」；本文侧仅保留**流程性**划界（V-12）。**这是有意为之，不是遗漏。**

## 关联

- **修订（非取代）**：`ADR-X.20` **V-25**（`:275`）+ D2 单 outstanding 叙述（`:79`）
- **补全**：真源 15 §4.3 关联流程（`:197-222`）缺「外部出向请求」一步 ⇒ V-13 收口
- **依赖**：`ADR-X.21` D1（`connections[]` + `PortPair`）/ D4（同步投递）/ D6（`send` false 抛）/ D7b（exposed 端口路由出四后缀）—— B-1、B-6、选项 C 的否决理由建立在其上；本文要求追加其 Status Update（V-14）
- **载体文档**：`docs/architecture/17-tlm-unit-poc-verification.md` v0.2 —— §6 P0 节是本文的实施判据；⚠️ 本文的 D4 措辞**收紧于** doc17 裁决 4（后者「可证伪性来自通道+状态」的表述若单独读，可能被误解为可删回声比对，故本文 D4 明文「回声比对 SHALL 全数保留，三条违例为增量」）
- **下游**：`backlog: cpptlm-tlm-unit-poc` · `ADR-X.19`（Legacy 清退，不受本文影响）
- **审稿**：`.rddf/reviews/ADR-X.18.md`（oracle 一审 BLOCKER-1/BLOCKER-2 闭合证据 + 复审 2 SF + critic 3 SF/6 NIT 逐条处置）

## Status Update

- **2026-12-05 · 关联 change 已实施并归档（本 ADR 仍 Proposed，签发与否由 architect 决定；本条不改变 D1~D13 决策内容）**：
  - `cpptlm-tlm-unit-poc` 已提交（`1095710a`）并归档（`be5051db` → `openspec/changes/archive/2026-12-05-cpptlm-tlm-unit-poc/`）。本 ADR 的 D2（入向方向双向校验）/ D3（出向请求 `encode_external_request`）/ D3b（出向响应打标保留 `cmd`）/ D5（`ShellOutstanding` 按配对通道分槽）已落地；`[tlm_unit][poc]` 22 cases + `[poc_ledger]` 6 cases 绿（全量 2633 cases 全绿）。
  - **AC 回填**：立项后 change AC 编号已回填为 `openspec/changes/archive/2026-12-05-cpptlm-tlm-unit-poc/proposal.md` 的 `## Acceptance`（`P-0.1/P-0.2/P-0.3/P-0.5/P-4.3/P-5.4/P-5.4b/P-5.5/P-6.1` 等，1:1 对应 doc17 §6）。
  - **未落面（不在 poc 范围）**：D3b 的「单靠 `isBound()` 不足 ⇒ binder tag + 二次绑定断言」核心实现归 `ADR-X.22` 的 json-assembly change（poc 只在 PoC 本地接线加守卫，见 P-4.5）；`payload_type` 注册强制归 `cpptlm-tlm-unit-core-consolidation` M5。
  - ⚠️ **本 ADR 仍为 Proposed**：转 Accepted 需 architect 签批（build agent 不改签批状态）。
- **2026-12-06 · 外部 Packet 平面改「注册投递」（`cpptlm-tlm-unit-core-consolidation` M1 落地；**本条只更新「后果」描述，不改 D1~D13 决策内容**）**：
  - **变更面**：`TlmUnit` 外部 Packet 平面的**投递时机**由「组合投递」（`SimplePort::send` 直调对端 `recv` ⇒ 同步处理）改为「注册投递」（`recvReq` **入队** ⇒ 接收方在 `tick()` 开头 drain 消费）。落点：`include/core/tlm_unit_packet_port.hh`（`TlmUnitPacketPortTarget::recvReq` ⇒ 入队）+ `include/poc/poc_unit.hh`（`drain_external_inbound()`：drain-all，端口序 `[req_in, req_in2, resp_in]`）。
  - **F-11 / B-1 / R2 的「后果」描述随之更新**：「同步投递 ⇒ 成环即无界递归 ⇒ **栈溢出，不可诊断**」**不再成立** —— 成环改为**队列增长 / livelock**（可诊断、无栈溢出）。⛔ **改的是后果，不是义务**：装配期环检测义务（`ADR-X.21` 2026-12-04 SU / 本 ADR V-14）**原样保留**（覆盖范围见该 SU 的分述，⛔ 不得写成「义务已落地」）。
  - **E-1 仍有效**：「不采纳运行时 `Packet::hop_count` 深度守卫」的理由（合法深拓扑与环在跳数单维度上不可区分）与**重新考虑的条件**（拓扑装配开放给用户自写 JSON 时 SHALL 重议）**均不变** ⇒ 注册投递不改变该结论。
  - **D4 口径保持**（详见 `ADR-X.21` 2026-12-06 SU）：**投递**仍在同一 `send` 调用内完成（对端 `recvReq` 即时入队）；延后的只是**处理**（消费在接收方下一拍）。
  - **实测**（形态 A 单笔闭环，独立探针）：`sent_at=2` → `recv_at=4`（组合投递基线 `recv_at=3` ⇒ **+1 拍**；在途窗口 1 → 2 拍）。活性看门狗阈值 6 **保持不变**（**沉默窗口长度未变**，仅参考点后移 1 拍）⇒ `poc_s16` 预算 `tick(8)` → `tick(9)`。
  - ⛔ **不改变**：本 ADR D1~D13 的决策内容、Verification 判据集合、Proposed 定位与既有回滚路径。
- **2026-12-07 · 选项 C 理由① 的**窄口径豁免** + E-1 重议结论（由 `ADR-X.22` 2026-12-07 SU 的方向裁决触发；**本 ADR 正文不改**）**：
  - **背景**：装配期需要在 `Packet::type` **不可知**的时刻（装配期）判定方向 ⇒ `ADR-X.22` 裁决采用**端口级 C++ 方向属性**作装配期结构标注 —— ⚠️ **正口径**：**initiator/master 侧**端口构造期声明「其在唯一 `PortPair` 上**发起**的是请求还是响应」；物理 pair **仍双向可流**，属性**只**决定该 pair 的边进哪个方向子图（详见 `ADR-X.22` 2026-12-07 SU 的方向属性 4 条）⇒ 该属性与本文 D1 的 `Packet::type`（方向的**唯一运行时真源**）表面上构成「同一事实两套真源」⇒ 即本文**选项 C 理由①**。
  - **窄口径豁免（本次裁决）**：豁免范围**严格限定**为「装配期**结构**标注」—— 该属性 ⛔ **绝不用于推导、覆盖或校验 `Packet::type`**；`Packet::type` 仍是方向的唯一运行时真源，本文 D1 **不变**。⇒ 不构成「两套真源」的实质理由：属性陈述「该**端口**承载哪类方向」（结构事实），`Packet::type` 陈述「这一笔**事务**是请求还是响应」（实例事实）⇒ 两者可独立判定，后者不被前者决定。
  - **选项 C 理由②（与 `ADR-X.21` D7b 的硬冲突）维持**：方向由**端口名**承载 ⛔ 仍不采用（四后缀在 ChStream 平面已是机判字符串，升格会造成跨平面契约强度不一致）。
  - **E-1 重议（条件**尚未**触发；本次**提前**（保守）重议）**：E-1 的「重新考虑的条件」原文 =「**一旦**拓扑装配**开放给用户自写 JSON** ⇒ 深度守卫 SHALL 立即独立立项重议」⇒ `cpptlm-tlm-unit-json-assembly` 尚在 backlog、**尚未**开放 ⇒ ⚠️ **触发条件尚未成立**（本文上一版误记为「已触发」，已更正）⇒ 本次**提前**（保守方向）完成重议。**遗留义务**：条件**真正**触发（json-assembly 实施、装配面开放给用户自写 JSON）时 SHALL **再确认一次**本次结论（结论若变，须同步 `ADR-X.22` 的方向口径）。
    - **重议结论：维持否决，不推翻 E-1。** 理由：E-1 否决的对象是「运行时 `Packet::hop_count` 深度守卫」；其核心难点「合法深拓扑 vs 环在**跳数单维度**上不可区分」已被本次引入的**方向第二维度回答**（⇒ 难点被**回答**，而非被**推翻**）⇒ 该备选仍**不采用**，E-1 的三条不采纳理由（① 阈值语义与嵌套壳深度纠缠、② 风险暴露面小、③ V-14 一句话可闭合）**全部维持**。
    - **附带效果**：`ADR-X.22` 的 D7 方向口径落地后，装配期判环**不再依赖人工确认无环** ⇒ E-1「替代（已采纳）」栏的「+ D2 前的人工无环确认」在 JSON 装配落地后**由机判取代**（人工确认仅在 JSON 开放前有效）。
  - ⛔ **不改变**：本 ADR 的决策内容（D1~D8，含 D3b）、Verification 判据集合、E-1~E-4 正文、Proposed 定位与既有回滚路径。
- 2026-12-07 · **实施进度登记（PoC 归档 + 判据回填）**：`cpptlm-tlm-unit-poc` 已归档（2026-12-05，`[tlm_unit][poc]` **22 cases / 174 assertions**（2026-12-05 复测口径；⛔ 不固化计数，以实跑为准）；P-3.1/3.2/3.4 的 ASan 确定性断言交 CI backlog）⇒ **已按测试锚点回填 9 条**：V-5/V-6←`test/test_tlm_unit_poc_topology.cc:836` · V-7←`:580` · V-8/V-8b←`:368` · V-9←`:110`（+ `V-10 :444-509` · `P-1.1 :102` · `P-5.1 :786` 拼接覆盖） · V-10←`:444-509`（20 例穷举，注释直写 `AC-X18-V10`）· V-18←`:346` · V-19←`:549`。**仍 pending（5 条）**：V-1（TxnBlock/Cache Bundle 零 diff，需机械核对）· V-2/V-3/V-4（codec 出向/双向，无 `AC-X18-V*` 直接锚点；候选证据 = `test_tlm_unit_kernel.cc` 的 A-2/A-3/A-4，待逐条映射）· V-12（零回归，需实跑基线）。⇒ 本 ADR 仍 **Proposed**，转 Accepted 前置 = 上述 5 条回填完成。⚠️ **V-9 的「嵌套壳下 handle 仍逐位不变」子句无直接证据**（PoC form C 只验 tick 计数 / `unitName()` / TickEvent，无 packet 流量与 handle 断言；上游 `ADR-X.20` V-5/V-17⑤ 均未勾选）⇒ 该子句保持**未取证**，勿据 V-9 的 `[x]` 推定嵌套壳 handle 已验。

- **2026-12-09 · 判据回填（实施事实；无决策变更）**：**已勾 3 条**（V-1 / V-2 / V-3 —— 载体 `[tlm_unit][poc][poc_s08]` + `[poc_ledger]`；实现 `include/core/tlm_unit_codec.hh:428-439` `encode_external_request`、`:451-461` 出向响应打标、`include/core/packet.hh:46` `is_transaction_type`）；**未勾 2 条**：V-4（方向违例已 fail-loud，但**消息子句**「装配路径 + 实际 type 名」无断言 ⇒ 部分实现）、V-12（纯运行级判据、无专属 tag ⇒ 与 ADR-X.20 `V-9` 同口径）。
  ⚠️ 关联：本文 `V-1`/`V-2`/`V-3` 与 ADR-X.20 的 `V-15`/`V-25` 同属 P1.5 面，口径一致；本次回填**未改任何判据文本**。
  证据与回填清单见 `.rddf/reviews/tlm-unit-decision-alignment-audit.md`（§3）。⛔ 本段不代裁。


- **2026-12-15 · 覆盖补全回填（实施事实；无决策变更）**：回填 `V-4` / `V-12` 两条 ——
  - **V-4**：`test/test_tlm_unit_poc_topology.cc` 的 P-4.3 现断言方向违例消息含单元装配路径 + 实际 type 名（`tlm_unit.poc_path` + `PKT_REQ`）。
  - **V-12**：新增 `test/test_tlm_unit_kernel.cc` 用例 `X18-V12`（`[tlm_unit][guard][x18-v12]`：4 冻结头零 diff + 注册表无 `poc` 类型）；P1 `[tlm_unit]` 全量绿（实跑 166 cases / 1427 assertions，计数以实跑为准）。仍不承诺多入向汇聚（B-5 不变）。

- **2026-12-16 · D2 校验顺序句澄清（M4 边界校验单一入口；无决策变更）**：D2 正文「校验顺序 SHALL 为：payload 存在性 → 方向类别（四值分派）→ 身份」的现行有效读法以 M4 的 codec 单一入口为准：**空包 → 事务类型（`is_transaction_type`）→ payload 存在性 → 方向（`require_direction`）→ `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册 → `validate_block`**（类型优先于 payload ⇒ credit 包无 payload 仍报「非事务类型包」而非「缺失 payload」；方向先于身份 ⇒ 方向错的包不推进水位；身份先于 `payload_type`）。依据 = `core-consolidation` M4（T4.1 端口只投递 + codec 单一入口）与 `ADR-X.21` 2026-12-16 SU；main spec `tlm-unit-packet-plane` 已以 `## MODIFIED` delta 对齐。⛔ 不改变 D1~D8 决策内容、Verification 判据集合（V-18 仍以「非事务类型包」措辞为判据）与 Proposed 定位。

- **2026-12-18 · 转 Accepted（无决策变更；user 指令执行 P0 收尾）**：
  - **前置评估**：Verification **20/20 已勾**（V-1~V-19 + V-8b）。实施证据：PoC change `cpptlm-tlm-unit-poc`（已归档 2026-12-05；D2 / D3 / D3b / D5 落地）+ 后续 kernel / subtopology 等 change 的判据载体（V-14 环检测义务由 subtopology AC-10 + PPR-18 `684feea6` 承载，见 `ADR-X.21` SU）；判据回填见 2026-12-07 / 2026-12-09 / 2026-12-15 三条 SU 内锚点。
  - **残余限制承接（⛔ Accepted ≠ 全验证；按 `ADR-X.21` 2026-12-16 先例明示）**：
    1. **V-9「嵌套壳下 handle 仍逐位不变」子句无直接嵌套壳 packet-flow 证据**（2026-12-07 SU 已登记；现有邻近/间接证据 = PoC form A 三单元链 `poc_s04` 的 handle 逐位不变 + 上游 `ADR-X.20` V-5/V-17⑤）。机制上由 `ADR-X.20` D2「全局唯一 handle + 跨单元不翻译」保证，但**不宣称该子句已取证**；由后续 change 补嵌套壳 handle 回归（backlog 登记见 `.rddf/improvement-suggestions.md`）。
    2. **B-5 多入向汇聚** 不承诺（单入向是全部通道/回程论证前提；扩多入向须先扩本 ADR / 后续 ADR）。
    3. **D7 / E-2 单元自发事务** 不裁（需后续独立 ADR；见 doc16 §5 D3-β 前置）。
    4. **E-4** 不为 `PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 定义边界语义（只裁非事务类型包 fail-loud 的正确根因消息）。
    5. **D4 单通道单在途**（同一配对通道多笔 ⇒ fail-loud）；多笔在途需独立关联 token（`ADR-X.20` V-25 backlog）。
  - **Status 处置**：`## Status` 行末词由 `Proposed` 改为 `Accepted`；同步 `docs/adr/ADR-X-SUMMARY.md` X.18 行、`docs/adr/README.md`（`gen_adr_index.py --write`）、真源 `docs/architecture/{15,16,17}-tlm-unit-*.md` 状态引用。⛔ 不改 D1~D8（含 D3b）决策内容、不改 Verification 判据集合。

- **2026-12-20 · `ADR-X.25` 实施同步（多入 / 自发事务扩展；append-only · 不改决策文本）**：
  - **触发**：`ADR-X.25`（TlmUnit 通用基础设施）6 change 实施落地。
  - **SU 条款**：① `ADR-X.18` B-5 / E-3「只承诺单入向」由 `ADR-X.25` D25-7 扩展为**允许任意多 Target 端口**，回程/冲突按 `ADR-X.25` D25-3；② D7 / E-2「自发事务排除」由 `ADR-X.25` D25-7 扩展为**支持自发事务与完成归属/账本协议**；③ 2026-12-07 SU 方向属性口径修订为：`PacketDirection` 仅 legacy 单向模式，canonical pair 用显式进出口模式声明（`Packet::type` 仍唯一运行时真源）；④ D4 单通道单在途语义不变（仅壳内 ChStream 配对通道；Packet 链路 N outstanding 见 `ADR-X.25`）。
  - **不改**：本 ADR D1~D8 其余条款、Status（Accepted）；`include/core/tlm_unit_codec.hh` / `TxnBlock` 8 字段零变更。
  - **关联**：`ADR-X.25` · `cpptlm-tlm-unit-txn-runtime` / `cpptlm-tlm-unit-general-resolver`。

- **2026-12-24 · 载体文档归档（append-only · 不改决策文本）**：
  - **触发**：change `cpptlm-tlm-unit-retire-poc` 退役 PoC 代码面（`include/poc/` + `src/poc/` + `test/test_tlm_unit_poc_*.cc` + `cpptlm_poc` target，commit `69ac52f1`）与 spec（`openspec/specs/tlm-unit-poc-verification/`）后，**载体文档** `docs/architecture/17-tlm-unit-poc-verification.md` 已从真源 1 移出，归档至 `docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md`。
  - **版本承接**：本文「关联」段（`:211`）原指载体文档 **v0.2**；本次归档快照为 **v0.3**（含 v0.2→v0.3 的 critic 轮 0 BLOCKER + 1 SHOULD_FIX + 3 NIT 修订）⇒ 归档件即 v0.3 全文，判据来源仍可追溯。
  - **载体链不中断**：载体文档**原正文不变**，仅迁移路径并在顶部新增归档说明（归档件只读、不重写）。本文 D4 措辞**收紧于**载体文档 §5 裁决 4 的关系不变。
  - **判据去向（⛔ 不概括为「已迁」）**：载体文档 §6 的 P 判据（审计口径 **47** 条 —— 2026-12-09 收录 `P-6.2a`/`P-6.2b` 后；此前 45）按退役 `openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/design.md` §3 **分别**处置为 `migrated` / `covered` / `drop` / `superseded` 四类 ⇒ **⛔ 非全部迁移**（`drop` = fixture 私有或已被标准测试覆盖；`superseded` = 被 `ADR-X.25` D25-3「允许任意多入向」取代）。
  - **延期判据（⛔ 归档不代勾、不勾销）**：载体文档仅剩 **V17-17 / V17-21** 两条未勾；其 `deferral-rationale`（D4）**仅关闭本轮审计 objective**，**复核义务延续至 2027-03-22**（登记见 `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` 的 D4 行 + `.rddf/improvement-suggestions.md`「未到期」）。⛔ 本次归档**不代勾、不勾销**这两条判据；其闭环条件涉及「修正载体文档 §6」，而载体文档归档后只读 ⇒ **实施承接载体待另案指定**（不阻塞归档：义务已在台账在案且到期复核点明确）。
  - **残余限制的现行状态不变**：2026-12-18 SU 所列 5 条残余限制**及其 2026-12-20 SU 对其中第 2/3 项（B-5 多入向 / E-3 自发事务）的扩展**均保持现行有效 —— 本条**不恢复、不收窄**任何限制。
  - **⛔ 不改变**：本 ADR 的决策内容（D1~D8）、Verification 判据集合、Status（Accepted）、既有回滚路径。
  - **决策记录**：`.rddf/reviews/17-tlm-unit-poc-verification-archive.md`

## 修订记录

- **2026-12-25 · Tier 1a · 事实勘误（路径）**：正文活引用 `include/tlm/` → `include/tlm_legacy/`（1 处 / 行 37）；base commit `d53690a9`；依据 Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`；**决策语义零变**（仅路径前缀替换，无决策增删改）。

- **2026-12-25 · Tier 2 · SU 决策口径回写（`ADR-X.25` 扩展 · consolidation）**：正文 **D7 / B-5 / E-2 / E-3 / V-12** 的「多入向 / 自发事务 / 外部跳并发」承诺回写为当前有效语义。**等价性**：原正文语义 = 「本 ADR 只承诺单入向转发（B-5）/ 不裁单元自发事务（D7/E-2）/ 不承诺多入向汇聚（E-3）/ 不放开外部跳多笔并发（D7）/ 实现若引入 SHALL 先扩本文（V-12）」⇒ 当前有效语义 = 本 ADR 2026-12-20 SU ①/②/④（`ADR-X.25` D25-7 **扩展**为允许任意多 Target 端口（回程/冲突按 `ADR-X.25` D25-3）/ **支持自发事务与完成归属/账本协议** / **TlmUnit↔TlmUnit Packet 链路允许 N outstanding**，单 outstanding 仅保留于壳内 ChStream 配对通道；D4 单通道单在途不变）+ 2026-12-24 SU「残余限制现行状态不变」⇒ 回写后语义 = 原承诺 + 「已由 `ADR-X.25` D25-3/D25-7 扩展、现行口径以 `ADR-X.25` 为准（本文侧仍为残余限制，见 2026-12-18 SU）」；⛔ **未**放宽本文侧残余限制、⛔ **未**新增/删除任何 SHALL 义务、⛔ V-12 其余判据与 `[x]` 状态不变。依据 `ADR-GOV-01` D3(b) + D5 + 本 ADR 2026-12-18 SU（残余限制 5 条）/ 2026-12-20 SU ①/②/④ / 2026-12-24 SU；base commit `d53690a9`；oracle + critic 双审（报告 `.rddf/reviews/adr-x-stocktaking-tier2-round2-review.md`）；**决策语义零变**（有效语义 = 正文 + 全部有效 SU，回写后与回写前一致；既有 SU 原文零改动）。
