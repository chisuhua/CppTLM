# ADR-X.18 审稿报告 — TlmUnit 转发与方向契约

- **产物**：`docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`
- **档位**：`arch`（落点 ∈ `arch-docs.json::arch_paths` 的 `docs/adr`）
- **意图（送审给定）**：让 `TlmUnit` 能表达「转发不是自己发起的事务」并让边界知道方向；范围排除单元自发事务 / `SenderState` / Packet 平面时序改造 / `TxnBlock` 字段变更 / 外部跳多笔并发
- **日期**：2026-12-04
- **额度**：oracle 1/1（一审）+ oracle 复审 1/1（只验 BLOCKER 闭合）+ critic 0/1（进行中）
- **编号说明**：原拟 `ADR-X.22`；2026-12-04 用户裁决「BlueModule 已遗弃，无需保留占位」⇒ 复用 **X.18**，解除保留登记于本文 V-15

---

## 一 · 判定汇总

| 轮 | 结论 | BLOCKER | SHOULD_FIX | NIT |
|---|---|:---:|:---:|:---:|
| oracle 一审 | **APPROVE_WITH_CONDITIONS** | **2** | 3 | 2 |
| oracle 复审（只验闭合） | **APPROVE_WITH_CONDITIONS** | **0（两条均判「已闭合」）** | 2（新增于复审轮） | 1（新增于复审轮） |
| critic | 进行中 | — | — | — |

---

## 二 · 一审 2 条 BLOCKER 与闭合证据

### BLOCKER-1（落点 D4 + V-8/V-9）— D4 掏空 V-3c/V-25 可证伪性

**根因（我方承认）**：doc17 裁决 4 的正确论证是「每通道各自单在途 ⇒ 期望 handle 独立已知 ⇒ **I3 回声在该通道上仍可证伪**」（回声保留、通道+状态为增量）；本文初稿转写为「可证伪性来自通道+状态，**不来自 handle 差异**」⇒ **字面授权删掉 handle 比对**，属转写削弱。

复审确认的闭合证据：
- ① 事件×状态迁移表已落地（E1~E5 × 违例前置 × 动作 × 迁移）；
- ② 「回声比对 SHALL 全数保留，三条违例为增量非替代」明文入 D4，且与既有 `complete_from_leaf` 语义一致（`include/core/tlm_unit_codec.hh:147-162`，F-8 的「throw 在 reset 前」属实）；
- ③ 时序谓词已从「历史上从未 awaiting」改为**当前配对周期**，并在表末 ⛔ 禁历史读法；
- ④ 8 步快乐路径轨迹与表逐事件自洽（⑤ C 解 REQ_C、⑦ M 解 RSP_M）；
- ⑤ V-8④（`awaiting(H)` 收 `H′` ⇒ 抛）+ V-8⑤（腿错 / 时序倒置可分）给出机判 fixture；
- ⑥ V-9/V-10 重述合法并存态与表覆盖完备性。
- ⭐ 复审专项：第 1 轮指出的「按『每槽独立 arm』读 ⇒ 规则②在快乐路径上必抛」**歧义已消除** —— 腿由 `Bundle 类型 + awaiting 集合`共同决定，终端应答形态被显式判合法。

### BLOCKER-2（落点 D3 + V + 回滚段）— 出向响应从不打 `PKT_RESP`

**这是本轮最有价值的发现**：本文新增了 D2 的 `isResponse()` 校验，但实测 **`PKT_RESP` 在整个 Packet 平面 0 处赋值** —— 只存在于 ChStream 适配层（`stream_adapter.hh:136,227` / `dual_port_stream_adapter.hh:171` / `bidirectional_port_adapter.hh:130` / `cep/cohif_direction_traits.hh:37`）；`encode_external_response`（`tlm_unit_codec.hh:174-177`）不动 `type`；`clone_for_split` 使响应**继承请求的 `PKT_REQ`**（`src/core/packet_clone.cc:16`）⇒ **合法响应会被 D2 全判违例、快乐路径全红**。而现有 45 case 靠测试**手工打标恰好 8 处**（`test_tlm_unit_kernel.cc:264/357/503/513/524/576/974/985`）掩盖了它。

闭合证据：新增 **F-13**（实测事实）+ **D3b**（SHALL 置 `PKT_RESP`，显式授权"既有函数行为补全"）+ **V-3**（「D2 与 D3b 同批才可绿，缺一即红」）+ 回滚段措辞改「新增函数 + 一处既有函数行为补全」+ R4 风险行。
复审另确认：反向组合（只上 D3b 不上 D2）**无害**（打标是幂等规范化，现调用点全在测试且已手工打标 ⇒ 影响面 0，V-12 兜底）⇒ **无漏掉的有害组合**。

---

## 三 · 一审 SHOULD_FIX / NIT 处置

| # | 处置 |
|---|---|
| SF-1（B-1 环检测要求悬空） | ✅ 新增 **V-14**（要求 `ADR-X.21` 追加 Status Update 登记装配期环检测义务）+ B-1 过渡纪律；⛔ 删掉了指向不存在判据 doc17 P-4.6 的悬空引用 |
| SF-2（B-4 无取证方式） | ✅ 补「合成 fixture 构造 `completion=REASSEMBLE ∧ sibling_total=2`」句 + D6① 与 V-6 字段口径统一为「除 handle 外 7 字段」 |
| SF-3（D1 范围越界 + 事实过宽） | ✅ D1 加范围限定句（载体分配裁决 / 不裁 cmd 保全 / D4 不以携带 cmd 为前提）+ 代价段改为**分路径**表述（clone 路径 `packet_clone.cc:15` 继承 vs 应答方 `acquire()` 新起包丢）+ Metadata 删 P-0.5 |
| NIT-1（V 计数） | ✅ 现 V-1~V-16 与 Metadata 一致（复审后增 V-8b ⇒ 见 §五） |
| NIT-2（回声违例后槽态未规定） | ✅ B-6 与 V-7 划清：send 失败 ⇒ 槽复位；回声违例 ⇒ **不复位**（配对已不可信，fail-loud 即终态） |

**作者自纠（第 1 轮未发现，主动登记）**：
1. 选项 C 原否决理由「`SimplePort` 无方向语义」**是事实错误** —— 实测 `MasterPort::recv→recvResp`（`master_port.hh:41-49`）/`sendReq`（`:52`）、`SlavePort::recv→recvReq`（`slave_port.hh:41-47`）/`sendResp`（`:52`）确实按角色区分方向。⇒ 已换理由（① 与 `Packet::type` 构成同一事实两套真源；② 与 `ADR-X.21` **D7b** 明文冲突），**结论不变**。复审确认新理由成立。
2. F-10 行号 `packet_clone.cc:17` → **`:15/16`**。

---

## 四 · 复审新增 2 条 SHOULD_FIX 的处置

### SF-①（落点 D4 腿选择规则）— recency 选腿在合法交错下假阳性抛 ⭐ 采纳并改进

**审查者给的场景**：`RSP awaiting(H1)` → `E1` arm `REQ(H2)` → 叶先回交 txn1 响应 → 按「最近 arm」解到 `REQ`(H2) → 回声不符 ⇒ **抛**（明明合法）。

**已修**：E4 腿选择改为**回声驱动**，并在 D4 明文 ⛔ 禁止任何按时间序/最近 arm/到达顺序的猜测式选择：
- `CacheReqBundle` 回交 ⇒ **恒解 `REQ`**（`RSP` 不承载请求，无歧义）；
- `CacheRespBundle` 回交 ⇒ 解**回声 handle 匹配的那条 `awaiting`**（handle 全局唯一 ⇒ 至多一条）；两条都不匹配 ⇒ 抛；
- 回声为 **0**（叶漏写）⇒ 仅当**恰有一条** `awaiting` 时可覆写；**两条同时 `awaiting` ⇒ 抛（歧义）**。
⚠️ **改进点（超出审查者建议）**：审查者建议「两条 awaiting 都不匹配 ⇒ 抛」，但**漏了 handle==0 的双 awaiting 歧义**——叶子漏写时无回声可比 ⇒ 若仍按 recency 选就是回到原缺陷。本文显式判该情形为**抛**，把「叶子必须回声」升级为并发场景下的硬要求（与 X.20 的「单 outstanding 才可覆写」同源）。
⇒ 配套新增 **V-8b**：双 awaiting 的四例机判（解 RSP 不抛 / 解 REQ / handle=0 ⇒ 抛 / handle=H3 ⇒ 抛），并注明变异「改回 recency ⇒ 第一例必红」。

### SF-②（落点 D4 轨迹 ①/⑧）— 端点两步不在 E1~E5 内，V-9 无锚点 ✅ 采纳

已补 D4 末段「端点 arm/解触发」：`REQ` 的 arm = **E1 或 B-3 的 ingress/D3 出向路径**；发起方的外部入向响应解 `REQ` 属**外部平面配对**（靠 handle 查 `TransactionTracker`，X.20 D2:79 明文外部跳不受单 outstanding 限制），**不经 E1~E4 的壳↔叶事件** ⇒ V-9 逐事件验证时端点两步按 tracker 判定，⛔ 不得套用壳↔叶腿选择规则。

### NIT-③（`.rddf/reviews/ADR-X.18.md` 三处引用但不存在）✅ 本报告即落盘

---

## 五 · 遗留与收口义务

| 项 | 状态 |
|---|---|
| V 条目总数 | **V-1~V-16 + V-8b**；Metadata 计数段需在 critic 轮后统一（避免再出现「V 计数与实际不符」的同类 NIT） |
| V-11（X.20 SU：V-25 判据形式限定） | ⛔ 未执行 —— **收口动作**，待 critic 闭环 |
| V-13（真源 15 §4.3 补「外部出（请求）」第 6 步） | ⛔ 未执行 —— 收口动作。⚠️ doc15 审查已确认：**在 X.18 签发前补步 = 把未签批契约写进真源**，故本文故意推迟是正确的；且补步**只需改真源**，⛔ 不需给 X.20 追加流程图相关 SU（X.20 正文 D1~D9 结构不含该流程图） |
| V-14（X.21 SU：登记环检测义务） | ⛔ 未执行 —— 收口动作 |
| V-15（X.20 SU：解除 X.18 编号保留） | ⛔ 未执行 —— 收口动作 |
| V-16（doc16 §1.4 消歧） | ✅ **已提前落盘**（非悬空） |
| 状态行 | 仍为**起草中**；⛔ 审未完不得转已决 |
| doc17 侧转办（非本文缺陷） | P-4.5（二次 `PortPair` 绑定）不在本文 V 覆盖内 ⇒ 已从本文 AC 映射段删除，归属 `ADR-X.15` 决策 2b / X.21 族；其**实现归属缺口**已登记于 doc17 §6 |

## 六 · 下一步

critic（`arch` 档，判与 X.20/X.21/X.15 及真源 15/16/17 的冲突与一致性）→ 处置 → 执行 V-11/V-13/V-14/V-15 四处真源/SU 收口 → Status 转 `Proposed`。

---

## 六 · critic 轮（第 2 轮 · 档位 arch 继承）

**判定**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**

### 6.1 四个 focus 的核查结论（critic 全部直接读码，非转述 oracle）

| focus | 结论 |
|---|---|
| D5 走 SU 修订 X.20 V-25 是否合规 | ✅ **合规且有同文件先例**：① `ADR-X.20:301` 的 SU 首条被 `:302` 显式取代（「已被下条取代」）⇒ **新 SU 解除旧 SU 在本仓有先例**；② `ADR-X.20:317` 用 SU 收窄正文判据读法（「D2 正文不改，以本条为准」）⇒ D5 与 :317 同构。V-15 解除的「永久保留」本身是 **SU 级登记**（`:319`）而非正文决策，且有 2026-12-04 用户裁决授权 ⇒ **不构成反转已签批决策** |
| D4 是否自相矛盾 | ✅ **无矛盾**。critic 核实「两通道期望同一个 H ⇒ handle 相等不能区分误投」一句**不在 X.18 文本中**（出自 doc17:293）；X.18 D4 成立的理由是：**双 awaiting 时两通道 handle 必不同**（handle 全局唯一 + 同一事务的 REQ/RSP awaiting 窗口不重叠 —— E2 解 REQ 先于 E3 arm RSP）⇒「至多一条匹配」成立。⇒ ⭐ 这**补强了我在 oracle 复审轮的改进**（我加了 handle=0 双 awaiting 判抛，但没给出「为何双 awaiting 时 handle 必不同」的证明） |
| D3b / 选项 E / B-5 口径是否闭环 | ✅ 单入向内闭环（回程端口 = 唯一入向端口，结构确定，无需 senderState）；多入向由 B-5 显式排除 |
| 与 X.21 管辖边界 | ✅ 无重叠：X.18 = codec 面、X.21 = 装配面；B-1 环检测委托 V-14 登记 X.21 SU（实测 X.21 全文「环检测\|环路\|成环」= 0 命中 ⇒ 委托必要且未越权）；P-4.5 排除归 X.15 决策 2b（`:60` 已核实）；B-6 在 X.21 D6 之上补槽释放，互补 |
| 未决是否写成已决 | ✅ B-3 的 ingress 转发者**有入向请求**，handle 分配是 X.20 D2 入站双模式既有语义 ⇒ 未越 D7 线；D3b 对 X.21 D5 **无隐藏依赖**（打标是幂等规范化，copy/非 copy 下均安全；现调用点全在测试且已手工打标 **8 处逐一核实**） |
| V-8b 可机判性 | ✅ 四例均为具体状态构造 + 期望 + 变异；V-10 原则可机判（20 组合可枚举）但机制未点名 |

### 6.2 critic 的 3 条 SHOULD_FIX 与处置

| # | finding | 处置 |
|---|---|---|
| CS-1 | **正文两处 V 编号枚举与 Verification 列表自相矛盾**：`:123` 把「环检测」记成 V-15、「保留解除」记成 V-16（正确为 V-14 / V-15，且保留解除的落点是 **X.20** 非 X.21）；`:137` 回滚段列 V-11/V-15/V-16 —— 错纳 V-16（它是 doc16 正文同步、非 SU）且漏 V-14 | ✅ 两处均已重写为统一口径（V-11 X.20 SU / V-13 真源15 / V-14 X.21 SU / V-15 X.20 SU / V-16 doc16 正文 / V-17 X.19 SU），并在回滚段区分「四处 SU vs 两处正文同步」 |
| CS-2 | ⚠️ **「理由见『已排除』」是悬空引用** —— ADR 里**不存在**「已排除」节（那是 subagent 输出的小节约定，不是 ADR 章节）；`:113` 与 `:145` 两处引用它，doc17 R11 又**跨文档**引同一节 ⇒ 后果是 **hop_count 阈值守卫的否决理由在仓内没有任何记录** | ✅ 新增 **「范围排除与取舍记录」节（E-1/E-2/E-3）**：E-1 完整登记 hop_count 备选方案（`packet.hh:59` + `packet_clone.cc:21` 现成）、三条不采纳理由、已采纳的替代、以及 ⚠️ **重新考虑的条件**（一旦装配开放给用户自写 JSON 即须重议）；E-2 澄清 B-4 只裁「不得改写已写入值」不裁「谁首次写入」；E-3 说明 B-5 无机判落点是**有意为之**。三处悬空引用全部改指实际节/实际文档 |
| CS-3 | **消歧覆盖漏了 `ADR-X.19`**：X.18 `:13` 点名 `ADR-X.19:14` 为「靠本段消歧」的历史陈述，但 V-15 只及 X.20、V-16 只及 doc16 ⇒ X.18 签发后 `X.19:14`「X.18 为 BlueModule 保留」与 `:100`「X.18 未签发」即变**错误陈述**，而 X.19 是 Proposed、下游正在规划 Legacy 清退 | ✅ 新增 **V-17**（要求 X.19 追加 SU 更正；或显式登记不补的理由，⛔ 不得默认忽略） |

### 6.3 critic 的 6 条 NIT 处置

| # | 处置 |
|---|---|
| N1（F-9 引「真源 15:193」，实为 `:195`） | ✅ 已改 |
| N2（Metadata「V-1~V-16」未含 V-8b） | ✅ 已改为「V-1~V-17 + V-8b」 |
| N3（doc17:543 状态措辞 stale） | ✅ 已改为「oracle 两轮 + critic 已闭环，0 BLOCKER；待收口执行 V-11/V-13/V-14/V-15/V-17」 |
| N4（V-10 未点名机制，可读成人工表审） | ✅ 已改为「穷举驱动测试覆盖 20 例」，并注明 **E5 在该展开下恒为 no-op**（不得据此判表不完备） |
| N5（V-14 走 SU 而非正文修订宜注理由） | ✅ 已注：X.21 评审已终态，改正文 = 重开已审定内容；其 SU 段已存在可承载 |
| N6（B-5「不得静默按单入向编码」无机判落点） | ✅ 采纳「注明有意为之」选项，写入 E-3（⛔ 不在本文新增判据，因 PoC 阶段无多入向拓扑；改由 PoC change 义务承载） |

### 6.4 X.18 三轮合计

| 轮 | 结论 | BLOCKER |
|---|---|:---:|
| oracle 一审 | APPROVE_WITH_CONDITIONS | 2（D4 转写削弱回声 · D3b 缺失致 D2 会误拒合法响应）→ 均已闭 |
| oracle 复审（只验闭合） | APPROVE_WITH_CONDITIONS | 0（两条判「已闭合」）+ 2 SF（recency 选腿假阳性 · 端点两步无锚点）→ 均已闭并改进 |
| critic | APPROVE_WITH_CONDITIONS | **0**；3 SF + 6 NIT 全闭 |

**双审要求**：✅ 达成。`mergeable: yes`。

### 6.5 收口义务清单（签发前必须逐条做完，未做即不算完成）

| V | 落点 | 类型 |
|---|---|---|
| **V-11** | `ADR-X.20` `## Status Update` | SU（V-25 判据形式限定） |
| **V-13** | `docs/architecture/15-…md` §4.3 | 真源正文（补「外部出（请求）」第 6 步）——⚠️ doc15 两轮均确认**不得提前做** |
| **V-14** | `ADR-X.21` `## Status Update` | SU（装配期环检测义务）——实测 X.21 现无该义务 |
| **V-15** | `ADR-X.20` `## Status Update` | SU（解除「X.18 永久保留」`:319`） |
| **V-16** | `docs/architecture/16-…md` §1.4 | 真源正文 —— ✅ **已提前落盘** |
| **V-17** | `ADR-X.19` `## Status Update` | SU（更正 `:14` / `:100` 序号陈述） |

⛔ 本文 Status 仍为**起草中**；上述执行完毕方可转 `Proposed`。
---

## 七 · 收口执行与跨 ADR-X.* 对齐审查（2026-12-04，用户指令）

### 7.1 四处 SU 已执行（X.18 转 `🟢 Proposed`）

| V | 落点 | 内容 |
|---|---|---|
| V-11 + V-15 | `ADR-X.20` SU（**合并为一条**，同文件多处陈旧引用一次承接） | ① 承接关系（P1 只裁单单元，转发由 X.18 承接）② **V-25 判据形式收敛**为「同一配对通道上多笔 ⇒ fail-loud」（意图不变，仅表述更正）③ 与 D2「外部跳不受此限」正交 ④ `complete_from_leaf` 异常路径的**两种语义划分**（回声违例保持占用 = 有意；send 失败须释放）⑤ **解除「X.18 永久保留」占位登记** ⑥ 声明不改 D1~D9 / V-1~V-26 / 冻结面 |
| V-14 | `ADR-X.21` SU | 登记**装配期环检测义务**（D3/D3b 只裁「能否解析」与「是否同平面」，未裁成环）+ 归属 D2 change design + 判定复用 `classify_endpoint`（⛔ 违反 D3 禁双实现）+ 过渡纪律 + ⛔ 不采纳运行时深度守卫（指回本文 E-1） |
| V-17 | `ADR-X.19` SU | 更正其 `:14`/`:100` 的「X.18 为 BlueModule 保留」表述；保留历史事实（BlueModule 从未签发、计划文件已删）；⚠️ 提醒下游**以文件名而非编号**引用 |
| V-13 | 真源 15 §4.3 | 关联流程 **五步 → 七步**：补「外部出（请求）」+「壳内出（转）」，并补 **D2 入向方向校验**（含校验顺序：payload → 方向 → 身份）与 **D3b 出向响应打标**；加通道分槽注记与单入向/非自发事务的划界 |
| V-16 | doc16 §1.4 | 序号消歧（前轮已落） |

### 7.2 跨 `ADR-X.*` 全量对齐审查（21 份）

#### 命中并已修的冲突（2 条，均在本文范围内）

| # | 冲突 | 实测证据 | 修法 |
|---|---|---|---|
| **A-1** | **`PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 在 `TlmUnit` 边界上行为未定义**，且失败消息**误导根因**。本文 D1/F-4 列举 4 值但 D2 只断言 2 值 —— 而 credit 包**确实流经** X.21 D2 指定的 `TlmUnitPacketPort` 基类 | `include/core/master_port.hh:29,61`（`isCredit()` 分支）· `include/core/slave_port.hh:18` · ⭐ `include/core/packet.hh:245` 的 `if (payload && !isCredit())` 证明 **credit 包本就有意不带 payload** ⇒ 现行 `decode_external_*` 先查 `!pkt->payload` 会报「请求缺失 payload」，把**「包类型不对」误诊成「包是空的」** | ✅ D2 补校验顺序（**payload → 方向四值分派 → 身份**）+ 新增 **E-4** 范围排除（含重新考虑条件）+ **V-18**（不带 payload 的 credit 包 ⇒ 断言消息分类正确） |
| **A-2** | ⭐ **`send` 返回 false 在本仓有两套互相冲突的语义**，本文 B-6 无差别判抛会把**合法流控变成硬错误** | ① `include/core/simple_port.hh:57-63`：false = **无绑定/不可投递**；② ⭐ `include/ext/credit_stream.hh:16-23`：`if (current_credit > 0) {...return true;} return false;` ⇒ false = **信用耗尽（合法背压）**。二者都叫 send、都返 false、含义相反 | ✅ 新增 **D8**：在 `TlmUnit` 边界上 false **只**表示「不可投递」；引入信用式流控出向 SHALL 先扩本文。佐证本仓主流做法是第三种（`src/tlm/router_tlm.cc:510-520` 耗尽走**排队 + `note_credit_stall`**，⛔ 不返 false）⇒ 本文裁决与既有主流一致 + **V-19** |

#### 核实后判为**无冲突**（记录以免后续重复质疑）

| 对端 | 结论 |
|---|---|
| `ADR-X.13`（stub 多 extension，已实施）与「TxnBlock 唯一」 | ✅ **不冲突**。X.20 的原话是「**唯一线上投影**」（身份/元域），非「payload 只能有一个 extension」；实测 `ErrorContextExt` 与 `TxnBlockExt` 并存且活跃（`include/ext/error_context_ext.hh:180,198` 调 `set_extension`）。⭐ 且 `replace_txn_block` 的 `delete p.set_extension(ext)` 按 SystemC 语义只回收**同类型旧指针** ⇒ 不触碰其它 extension ⇒ 本文 F-10 的「含全部 extension clone」与 X.13 一致 |
| `ADR-X.15` 决策 2b（isBound 防静默覆盖）/ `:105` 仅单层 exposed | ✅ 本文正确引用且**未越权重裁**；P-4.5 已显式排除出本文 AC 映射、归 X.15/X.21 族 |
| `ADR-X.16`（Router LOCAL 端口语义） | ✅ 无直接冲突；A-1 的处置使本文与「credit 属链路平面」的划分**显式一致**（E-4） |
| `ADR-X.20` V-25 / D2 | ✅ 字面冲突已由 V-11 的 SU 承接（且本仓有「新 SU 解除旧 SU」先例：X.20 `:301` 被 `:302` 显式取代） |
| `ADR-X.21` D1/D4/D5/D6/D7b | ✅ 无重叠裁决（X.18 = codec 面，X.21 = 装配面）；B-6 在 X.21 D6 之上补槽释放，互补 |
| `ADR-X.1/6/7/8`（被 X.20 取代） | ✅ 四者的 `## Status Update` **均已登记取代关系**（实测 X.20 的声明属实），本文引用其结论时一律走 X.20，不直引被取代正文 |

#### 发现的**范围外**问题（只登记，本轮不改）

| # | 问题 | 为何不在本轮修 |
|---|---|---|
| **O-1** | ⚠️ `ADR-X.3-reset-strategy.md:330` 声称 reset 会调 `TransactionTracker::instance().clear_all()` —— **该方法不在 `TransactionTracker` 上**（`clear_all()` 属 `include/framework/debug_tracker.hh:254`）；`TransactionTracker` 实际是 **`reset_for_testing_or_fail()`**（`include/framework/transaction_tracker.hh:304`，账本非空 ⇒ fail-loud，按 A-24③(a)）。⇒ **X.3 的 reset 叙述与 X.20 的裁定及代码现状双重不符** | X.3 是独立已批准 ADR ⇒ 需自己的 SU + 独立审查；与 X.18「转发+方向」无关。建议单开 improvement |
| **O-2** | `ADR-X.1` 索引显示「✅ 已实施」、`X.8` 显示「✅ 已确认」，但二者**已被 X.20 取代** ⇒ 索引对读者**误导**（看不出已被取代）。根因 = `gen_adr_index.py` 的 `VOCAB` 封闭 9 项里**没有 superseded 态** | 属索引器/治理词表设计问题，影响全仓 70 份 ADR，远超本 ADR 范围。建议单开治理 improvement（加 `Superseded` 词或加「被取代于」列） |
| **O-3** | X.18 与 X.21 **同为 Proposed** ⇒ 整个 TlmUnit「外部平面 + 转发契约」目前**无一份是 Accepted**；PoC（doc17）的编码前置是 X.18 签发，而装配面证据还依赖 X.21 | 非缺陷，是**时序事实**；已在 doc16/doc17 登记「读到 Proposed ≠ 前置全清」。若需推进，下一步是两者的 change 立项而非再改 ADR |

### 7.3 收口后自检

| 项 | 结果 |
|---|---|
| `gen_adr_index --check` | **rc=0**；X.18 抽取为 **🟢 Proposed**；X.19/X.21 仍 🟢 Proposed、X.20 仍 ✅ Accepted ⇒ **新增 SU 文本未劫持任何一方的状态源行**（这是本仓已知陷阱：SU 里若出现以 `状态：`/`Status:` 开头的行会覆盖 `## Status` 段，本轮刻意避开） |
| `docs_sync_check --strict` / `agents_md_lint --all --strict` | rc=0 / rc=0 |
| 本文行数 | 218（≤250 参考线内） |
| V 勾选 | V-11/V-13/V-14/V-15/V-16/V-17 已勾（✅ 执行完毕）；V-1~V-10、V-18、V-19 为**实施期判据**，保持未勾（正确 —— 本文签发 ≠ 代码落地） |

### 7.4 收口边界（诚实声明）

- X.18 转 **Proposed** 表示**决策已定**，⛔ 不表示已实施：`encode_external_request` / `encode_external_response` 打标 / `ShellOutstanding` 分槽**均未落码**，V-1~V-10 + V-18/V-19 是留给实施期的判据。
- 真源 15 §4.3 已按 V-13 补步 ⇒ 真源与 X.18 现**口径一致**；但 §7 阶段表尚无「P1.5 转发契约」行，是否新增由下一轮 doc15 修订裁。
- O-1/O-2 是本次对齐审查的**净新增发现**，与 PoC 无直接关系但属同族治理缺陷，已登记不静默丢弃。
## 八 · 收口后一致性同步（2026-12-04，用户指令「继续修订架构文档」）

双审闭环后，为使真源与已决内容对齐，做了以下**同步性修订**（⛔ 不含新决策）：

| # | 文档 | 修订 | 性质 |
|---|---|---|---|
| S-1 | 真源 15 §7 | 新增 **P1.5 阶段行**（转发与方向契约），落在 P1 与 P2 之间，列数与表体一致 | 登记已决 ADR 的实施位（此前 §7 无处安放 X.18） |
| S-2 | 真源 15 §9 | X.18 状态 起草中 → **🟢 Proposed**，并记双审与收口结论 | 状态同步 |
| S-3 | doc17 §5 编号约定 | ⚠️ **承认偏差**：原文要求「X.18 起草时须沿用『裁决 N』记法」，但 X.18 实际沿用了 ADR 惯例的 `D1~D8`（与 X.20/X.21 同形）⇒ 现有**三套同名不同义的 `D<n>`**。⇒ 约定**降级为「仅约束主题文档」**，ADR 侧靠「引用必带文档名」兜底；⛔ 不试图统一（改 X.20/X.21 编号会打断全仓引用链） | 事实修正，非新决策 |
| S-4 | doc17 §9 R1 / R1b | ① R1 的「`ADR-X.20` §4.3」误归属改正为「真源 15 §4.3」（与 H-1 同类错误，此前只修了 H-1 漏了 R1）；② R1b 由「待办」改为「✅ 已闭合」并保留原风险陈述供追溯 | 归属修正 + 状态同步 |
| S-5 | doc17 §11 + V17-13 | X.18 指针改 Proposed；**V17-13 勾选**（P0 节 gate 解除），并注明「已决 ≠ 已实施」 | 状态同步 |
| S-6 | ⭐ 本文 V-12 + doc17 §2.1 | 「45 case / **715** 断言」→ 改为**命令派生**（实跑 45 / **721**）。⚠️ 归档报告的 715 已因 `0044af64` 新增断言漂移 ⇒ 正是 AGENTS.md「计数一律用命令取，不固化精确值」警告的实例，**我在本文里犯了同一个错** | 判据口径修正 |

### 闸门（最终文本）

`bash scripts/test/docs_sync_check.sh --strict` rc=0 · `python3 scripts/test/agents_md_lint.py --all --strict` rc=0 · `python3 scripts/docs/gen_adr_index.py --check` rc=0 · `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` ⇒ **All tests passed (721 assertions in 45 test cases)**。代码改动 **0**。
---

## 九 · 2026-12-18 P0 收尾状态同步审查（oracle，其他审查）

- **对象**：P0 收尾文档 diff（`ADR-X.18` Status → Accepted + 2026-12-18 SU；`doc16` V16-6 回填 + 状态同步；`doc18` 状态同步；`ADR-X-SUMMARY` / `docs/adr/README.md` / `docs/architecture/{15,17,README}` 状态引用同步）
- **意图**：D5 已归档（V16-6 待回填）与 X.18 判据 20/20 已勾但 Status 仍 Proposed ⇒ 状态回填与引用同步；范围 = 仅文档/状态，不改决策内容、不改 Verification 判据集合、不改代码/测试
- **判定**：`APPROVE` · 0 BLOCKER · 3 SHOULD_FIX + 5 NIT（oracle 原始结论）
- **SHOULD_FIX 处置（全部已修）**：
  1. `docs/architecture/README.md` 三行状态（doc16/doc17/doc18）未同步 ⇒ 已同步（doc16 v0.5 / doc17 v0.3 / doc18 v0.4 已实施并归档；X.18 Accepted）。
  2. doc16 `:236` 行内「D3~D6 未实施」及「G3 `payload_type` 未落地」与更新后括号注矛盾 ⇒ 已改为「D3~D6 中 D3-β / D6 未实施」+「G3 已落地（M5，2026-12-08）」。
  3. X.18 2026-12-18 SU 证据清单误列 `json-assembly` 且「各判据行内锚点」不精确 ⇒ 已改为 kernel / subtopology（V-14 由 subtopology AC-10 + PPR-18 `684feea6` 承载），并改为「各条 SU 内锚点」。
- **NIT 处置（已修）**：V-9 子句「现有直接证据」→「现有邻近/间接证据」；「D1~D13」→「D1~D8（含 D3b）」+ backlog 指针；doc18 文档回填判据恢复原文 + 追加回填注；doc18 §1「当前唯一未勾判据」加「设计时点」限定；`ADR-X-SUMMARY` 505/514/517 行 stale 表述同步。
- **闸门（回退修正后重跑）**：`gen_adr_index.py --check` rc=0 · `docs_sync_check.sh --strict` rc=0 · `agents_md_lint.py --all --strict` rc=0。
