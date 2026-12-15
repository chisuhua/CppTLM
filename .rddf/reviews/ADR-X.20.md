# 审稿报告 — `ADR-X.20-tlm-unit-transaction-kernel.md`

- **ADR**: `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`
- **Status 转换**: `Draft` → **`Proposed`**（critic 后）
- **日期**: 2026-12-01 ~ 2026-12-02
- **审查者**: oracle（咨询 1 + 评审 1 + 闭合 1）→ critic（1 轮）
- **产物归属**: architect 收口时从审稿输出誊写（审查者只读）

---

## 〇 · 意图检查点处置

| 项 | 处置 |
|---|---|
| 意图陈述 | 用户明确 7 项决定：ADR+PoC / `TlmUnit : SimModule` / 拆分依赖单元内部 / 分片模块间 / `ProtocolDataExt` 由我决定 / 取代 BlueModule / 放开冻结可重构 |
| 是否存在 ≥2 种合理解读 | 分片「模块间 vs 连接单元」由 oracle 咨询裁决；其余由用户给定 |
| 是否调用 `question` | 否（用户已给 7 项决定） |
| 是否先行调 metis | 否（歧义已由 oracle 咨询覆盖） |
| 范围边界 | PoC = Packet-only 边界 + 容器统一；拆分/聚合/时间后置 Phase 2 |

---

## 一 · oracle 咨询（设计取舍）

**核心结论（采纳）**：
1. **ChStream 边界双向丢元数据**（`stream_adapter.hh:136-162` / `chstream_port.hh:67-73`）⇒ 事务层不能建在「payload extension 作跨边界真源」上。
2. `TlmUnit : SimModule` **不能**同时继承 `ChStreamModuleBase`（非虚菱形）；叶子 = `SimModule` 壳。
3. `ProtocolDataExt` 不用 `std::vector`、不用每 Bundle 模板 extension；用极小元数据头 + 复用 `payload->data`。
4. 分片三职责：记账（框架账本）/ 机械拆分（`TxnBoundary : TlmUnit`）/ 语义拆分（叶子内部）；不做无状态连接基类。
5. 时间：先修 Event 泄漏 + 稳定身份 tiebreak + 装配树内单钟；相位循环列为开放项。
6. 冻结实况：实际只守 `pcie_endpoint_ip.hh` + `cpptlm_emulator.h`；另 3 条路径是失效旧路径。

**弃用的替代方案**：payload-extension 事务层（A）、无状态连接基类、每 Bundle 模板 extension、`std::vector` 载荷、复活 `TLMModule` 钩子/`FragmentBuffer`。

---

## 二 · oracle 评审（第 1 轮）—— **REJECT**

6 条高影响 + 中/低意见，全部处置：

| # | finding | 处置 |
|:--:|---|---|
| O1 | D4 `type_id` 注册表用 `inline` 函数内 static，跨 DSO 与 `typeid` 同病，自相矛盾 | ✅ 改为单一定义单元 `type_registry.cc` + 显式 `register_type`；跨 DSO 唯一需共享库/导出，PoC 不支持；V-12 相应降级 |
| O2 | D2/D4 载荷机制不一致：`ProtoMetaExt` 在 ChStream 边界蒸发 | ✅ D2 拆成「外部 Packet 跳 = `ProtoMetaExt`」「壳内→ChStream 叶子 = Bundle 字段」；V-3 拆 V-3a/V-3b |
| O3 | V-6 与 tiebreak 不匹配（插入序随 JSON 变） | ✅ 排序键改 `(fire_time, phase_rank, stable_id, seq)`；R5 规定匿名 Event 不得参与同组竞争 |
| O4 | R0/V-7 全进程单钟与 DGpuBoard 每卡独立 EQ 冲突 | ✅ 限定「同一 `ModuleFactory` 装配树内」；引用码 `dgpu_board_shell.cc:26` |
| O5 | D7 混淆 CEP manifest 与 Catch2 守卫两条通道 | ✅ D7 重写两条通道；`--update --authorized-by` 对 PCIe 头不适用 |
| O6 | 未给 `ADR-X.8`/`ADR-X.19` 追加 Status Update | ✅ 两份均已追加（2026-12-01） |
| M1 | D1「`tick() final` 冲突」是假前提 | ✅ 改为「非 final 给 `TlmUnit` 自身子类逃生门；`PcieEndpointIP` 仍派生 `SimModule`」 |
| M2 | `TxnBoundary` 禁域状态无 Verification | ✅ V-11（具体 grep 命令） |
| M3 | 「取代 BlueModule」非超集 | ✅ D8 增 R1-R7 映射表；R7 显式 backlog |
| L1 | `payload_resize` 表述过度 | ✅ 修正为「非增长不动作；增长时清空重分配」 |
| L2 | Packet 端口 JSON 装配未定 | ✅ 架构文档 §8 开放项 |

---

## 三 · oracle 闭合复审 —— **APPROVE（9/9）**

9 条 finding 决策主体全部 PASS。随后清理其列出的 12 处口径残留（N-1~N-12）：
- N-1 V-1~V-10 → V-1~V-12；N-2 四层图补 `stable_id`；N-3 §1/§2「唯一全局时钟」收窄为「装配树内」；N-4 删除「超集」表述；N-5 措辞；N-6 V-12 降级为「同一链接单元内唯一」；N-7 冻结测试行号补 `:114-142`；N-8 删除「tick final 与现有覆写冲突」假前提；N-9 V-11 落具体命令；N-10 R5 匿名 Event 规则；N-11 R0 引码；N-12 `01 §4.3.2` 独立成节。

---

## 四 · critic 审查（profile: arch）—— **REJECT**

`mergeable: no` · `scope_exceeded: false`

### BLOCKER（1 条）

| # | BLOCKER | 处置 |
|:--:|---|---|
| B1 | D7 放开的 `pcie_display_device.hh` / `pcie_bundles_tlm.hh` **属已签批 `ADR-DGPU-08` §2.4 / Inv-3 的 4 头冻结集**；ADR-X.20 未给 ADR-DGPU-08 追加 SU，属「与已签批 ADR 冲突且未走修订流程」 | ✅ **已修**：D7 收窄为**只放开 `pcie_endpoint_ip.hh`**（不在 DGPU-08 4 头集内）；display/bundles 保持冻结，其放开登记为**独立治理决策**（需 ADR-DGPU-08 SU）。V-10、15 §7/§8 同步。 |

### SHOULD_FIX（4 条）—— 处置

| # | 建议 | 处置 |
|:--:|---|---|
| S1 | V-6 排序键无法覆盖「同单元多事件」ties | ✅ R2 增 `intra_id`（单元内确定性序号）；同一完整 key 两事件 ⇒ fail-loud；V-6 同步 |
| S2 | `ProtoMetaExt` 容量失败模式缺失（type_id >255 / len >65535） | ✅ D4 增容量边界 fail-loud；新增 V-13 |
| S3 | 未引用 `ADR-X.15`（SimModule exposed-port） | ✅ 关联章新增「复用（不受影响）」 |
| S4 | D7 与事务内核耦合弱，属独立治理决策 | ✅ D7 明确 display/bundles 放开属独立治理；本 ADR 只动 `pcie_endpoint_ip.hh` |

### NITS（3 条）—— 处置

| # | 建议 | 处置 |
|:--:|---|---|
| N1 | Metadata 仍写「待 oracle → critic 双审」 | ✅ 改为「oracle 闭环 APPROVE；critic BLOCKER 已修订，待复审」；审稿报告指针已填 |
| N2 | 15 §9 方向写反 | ✅ 改为「本文件所替代的当前实现」 |
| N3 | D2/V-3a「装配期或首个响应」不可判 | ✅ 收窄为「首个响应（装配期仅校验类型注册）」 |

---

## 五 · 收口结论

### critic 复审 —— **APPROVE_WITH_CONDITIONS**（`mergeable: yes` · 0 BLOCKER · `scope_exceeded: true`）

| 项 | 结论 |
|---|---|
| B1 | **PASS** —— D7 已收窄为只放开 `pcie_endpoint_ip.hh`；`ADR-DGPU-08` §2.4 的 4 头冻结集（含 display/bundles）保持不动。 |
| S1 | **PASS** —— 排序键含 `intra_id`；同一完整 key 两事件 fail-loud。 |
| S2 | **PASS** —— 容量边界 fail-loud + V-13。 |
| S3 | **PASS** —— 关联章引用 `ADR-X.15`（复用不受影响）。 |
| S4 | **PASS** —— display/bundles 放开登记为独立治理。 |
| N1/N2 | **PASS** —— Metadata / 15 §9 已改。 |
| N3 | **PARTIAL → 已修** —— `15 §5.1` 由「装配期或首个响应」改为「首个响应（装配期仅校验类型注册）」。 |

**复审后的 NITS 处置**：
- D7 ① 已点明「改 3 条 bogus 路径」；`pcie_endpoint_ip.hh` 路径本身已正确。
- `intra_id` 粒度为「同端口同拍多事件」补了规则（含单元内确定性事件序；无法定义则禁止多事件；P4 前定死）。
- 审稿报告重复标题/占位已清理（本文件）。
- `ADR-DGPU-08:116` 的 `pcie_bundles_tlm.hh` 路径漂移属**既有问题**（`scope_exceeded`），只登记、不返工本 change。

### ADR 完成标志（5 条）

1. 四要素齐（Metadata / ≥3 行选项对比 / 独立后果章 / 前瞻 Verification）—— ✅
2. oracle + critic 双审完成，BLOCKER 闭合并经 1 次复审 —— ✅
3. Status `Draft` → **`Proposed`** —— ✅
4. 关联 change 已登记（`backlog: cpptlm-tlm-unit-kernel`）—— ✅（立项后回填 AC）
5. 审稿报告落 `.rddf/reviews/ADR-X.20.md` + 元数据指针 —— ✅

### 遗留（交后续阶段，不阻塞本 ADR）

- `pcie_display_device.hh` / `pcie_bundles_tlm.hh` 的放开：需 `ADR-DGPU-08` Status Update 收窄 §2.4（独立治理）。
- BlueModule R7（实例级端口数）：backlog。
- Packet 端口 JSON 装配、相位循环：架构文档 §8 开放项。
- 实施（PoC）：待 planner 立项 → builder。

---

# 六 · 修订版审稿（2026-12-02 · 身份收敛 + Fragment 分层）

> 本节记录 **ADR-X.20 修订版**（D2/D3/D4 重写 + 新增 D9）的完整审稿链。
> 修订动因：实施期核对 gem5 外部先例 + 全仓盘点 ⇒ 发现仓内**多套并行的事务身份载体**，初版 `TxnIdExt` 是**第 6 套**，且表达力不足以承载链拓扑（与 Bundle 四元组转换**有损**）。
> 交付物：`docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（修订版）+ `docs/architecture/15-tlm-unit-architecture.md`（真源 §4.1~§4.6）+ `docs/architecture/02-transaction-architecture.md`（§10）。

## 〇 · 意图检查点处置（修订版）

| 项 | 处置 |
|---|---|
| 意图陈述 | 用户给出 3 项决定：① `TransactionTracker` 取**全局单例**；② `role` 用法不清 ⇒ 分析后**改名 `completion`** 或预留；③ 切 architect 按落地路径推进（ADR 修订 → 真源同步 → oracle → critic → 收口） |
| 是否存在 ≥2 种合理解读 | `role` 的语义（节点属性 vs 父侧动作）有 2 种读法 ⇒ **已消解**：定为「**由父写入的父侧动作分类**」，「根」由 `parent == 0` 派生 ⇒ 取消枚举 |
| 是否调用 `question` | 否（用户已把 `role` 的取舍授权给 architect 分析） |
| 是否先行调 metis | **是** —— 意图已定但歧义/slop/边界未枚举 ⇒ metis 1 轮（18→19 条），其输出作材料进 oracle 输入 |
| 范围边界 | 只决策**事务身份载体 + 事务层账本 + Fragment 层级归属**；不动 D1/D5/D6/D7/D8；Phase 1 只做「载体 + 边界 fail-loud」 |

## 一 · metis 缺口分析（1 轮）

产出 19 条（6 × P0 / 8 × P1 / 5 × P2）。**全部核实后处置**，其中 architect 自己认领 2 处事实错误：

| 类别 | 发现 | 处置 |
|---|---|---|
| **事实错误（architect 自认）** | 「`pcie_bundles_tlm.hh` 不含事务身份字段（已核）」**错误** —— 该文件含 `trans_id`（`ch_uint<32>`, `:69`）+ `requester_id`（`:68`）；当时只 grep 了 `transaction_id\|parent_id\|fragment_id\|fragment_total` | ⇒ D9 / V-10 改为**显式豁免**；ADR F-21 记录纠错 |
| **BLOCKER 级** | 窄字段截断（`vram_noc_adapter.hh:70` 64→32；`sdma_noc_adapter.hh:85` 64→16）⇒ 全局 handle 不可走 NoC/fabric/PCIe | ⇒ D2 作用域**限定在事务层自己的跳** + V-24 |
| **BLOCKER 级** | 「全局单例 ⇒ 单线程」**不成立**（`dgpu_board_shell.cc:211` `std::thread`） | ⇒ D3 加内部 `std::mutex` + V-22 |
| 歧义 | `completion` 语义 ADR 与真源互相打脸；`sibling_*` 与 `expected` 职责重叠；全局单例作用域三读法 | ⇒ 统一为「父侧动作分类」；`expected` **派生**自 `sibling_total`；作用域 = 进程级 + **单写者** |
| 边界 | 真实并发 / 跨 DSO / 多卡 / 测试 reset / 32-bit 截断 / 响应先到 / 迟到响应 / 发送失败 / extension reset 时序 / `stream_id` 仍是 `send()` 第三参 | ⇒ 逐条落为决策条款或 V 判据 |
| AI slop | `flags` 纯预留；「零转换」夸大；「漏写编译不过」不可实现；`first/last` 留在 TLM 侧与 D9 冲突；`NoCFlitBundle.flit_index` 也是拍序号 | ⇒ `flags != 0` ⇒ fail-loud；措辞改「同字段集 + 唯一转换对，语义零有损」；**删除**该不可实现断言；D9 改为**逐族裁决**（不宣称普适） |
| 缺失判据 | `handle` 分配器 / 账本生命周期 / `completion` 越界 / Bundle 映射表 / 迁移期双载体 / 观测等效 | ⇒ 新增 **V-19~V-26** + 真源 §4.2 映射表 + §4.6 逐项处置表 |

## 二 · oracle 评审（第 1 轮）—— **REJECT**（4 BLOCKER + 7 SHOULD_FIX）

**判定原文**：方向（唯一真源 + 唯一投影 + D9 分层）**不需要推翻重做**；4 条 BLOCKER 均在**条款**层。

| # | finding | 裁决 / 修法 | 落点 |
|---|---|---|---|
| **B1** | 跨 DSO 句柄别名（每 DSO 一份计数器各自从 1 起 ⇒ 插件 `handle=1` 命中主程序 `handle=1` ⇒ **静默跨事务污染**，V-3d 永不触发） | **裁决 = 单写者**（只主 DSO 分配 + 装配期检查）；**删除** V-3d 的 DSO 豁免；共享库单例（改 `cpptlm_core` 构建形态）登记 backlog | D2 / D3 / 选项 K / R15 / **V-26** |
| **B2** | 「壳强制覆写」使 I3/V-3c **恒真**（壳只能靠响应自带 `handle` 配对 ⇒ 循环论证） | **裁决 = Phase 1~4 壳内 ChStream 跳单 outstanding**（期望 `handle` 独立已知 ⇒ 可证伪）；流水化叶子不得包壳 ⇒ Phase 5 前置条件 = 独立关联 token；外部 Packet 跳不受限 | D2 / 选项 L / R17 / **V-25** |
| **B3** | `NONE`+`sibling_total>1` 合法但上游重数未定义；`expected` 未说明派生自哪条记录 | 改判**非法** + fail-loud；`expected := 首个到达的子块的 sibling_total`，全体一致否则 fail-loud | D2 / D3 / V-13 |
| **B4** | V-16 禁词与映射表**互斥**；`len` 与 `size` 双重真值 | Bundle 身份字段改名（3 改 + 5 同名）；`payload_len`（传输）与 `size`（协议）**明确为两个量** | D2 / V-15 / V-16 / 真源 §4.2 |
| **S1~S7** | `first/last` vs `sibling_*` 无约束；`ingress` 无退出条件 + V-14 恒真判据；窄字段清单不完整；三态 vs 有界账本；API 外泄 map 内裸指针 + O(1) 失真；`reset_for_testing()` 复用句柄；带宽收益数字失真 | 逐条落判据（V-13/V-14/V-19/V-24）+ 决策条款 + 数字纠正（**净增约 16 字节/Bundle**） | 见 ADR V-13/V-14/V-17/V-19/V-24 |

## 三 · oracle 复审（第 2 轮）—— **REJECT**（决策层已闭合，仅工件内部一致性）

**判定原文**：**4 条 BLOCKER 在决策层全部闭合**；REJECT 只针对**同一工件内部仍留有与新决策打脸的旧文本**（7 处 + 2 处顺手）——「不能因决策对了就放行工件自相矛盾」。

7 处全部修复：选项 I 行删「同款退让/显式豁免」；R10 + 真源 §4.3 补「单 outstanding」前提；V-13 补「全体子块 `sibling_total` 一致」+ `first/last` 改为「**不参与**事务身份交叉校验」；真源 §4.1/§4.4 同步 `expected` 来源、§4.3 补「只读自己写入的子块 completion」；真源 §4.5 补「`transaction_id` → `txn_handle`」+ V-16 补「`Cache*` 族不得存在 `transaction_id`」；「查表 O(1)」⇒ **O(log n)**；V-17 ②③ 分隔 + 「同一 epoch 内不复用」。

⚠️ oracle 预算（1 轮 + 1 复审）**已用满** ⇒ 剩余一致性问题交 critic 判定。

## 四 · critic 审查（profile: arch）—— **REJECT**（1 BLOCKER + 4 SHOULD_FIX + 5 NITS）

| # | finding | 处置 |
|---|---|---|
| **BLOCKER ①** | **与已签批 `ADR-X.1` 正面冲突且未走取代流程** —— `ADR-X.1`（✅ 已实施）的核心决策正是「`Packet::stream_id` + `TransactionContextExt` **双层同步**」+「`get_transaction_id()` 优先 Extension、**回退 stream_id**」+「`parent_id`/`fragment_id`/`fragment_total`」⇒ 被 D2/D4/V-14 **直接推翻**，而 ADR-X.20 关联章**只登记了 X.8/X.19**、漏了 X.1 ⇒ 仓库会出现两份互斥的「现行决策」 | ✅ **已修**：给 **`ADR-X.1` / `ADR-X.6` / `ADR-X.7`** 各追加 `## Status Update`（正文不改，取代**待本 ADR 转已决后生效**）；ADR-X.20 关联章新增**取代关系表**（含 `ADR-X.7` 的 `g_sub_tid{20000}` ⇒ 与全局 `handle` **两个 id 空间并存登记**） |
| **SHOULD_FIX 1** | `:278` / `:293` 仍写「`pcie_bundles_tlm.hh` 不含事务身份字段（已核）」⇒ 与 F-21/D9/修订二矛盾（同工件互斥） | ✅ 已改（关联章 + 修订段均改为「含 32-bit `trans_id` ⇒ **显式豁免**」） |
| **SHOULD_FIX 2** | V-3d「不在本地账本 ⇒ fail-loud」与 D3/V-19 的「条目真删 + 水位三态」**互斥** ⇒ 合法迟到响应会被误杀 | ✅ V-3d 收窄为「`handle >= next_issued_` 且不在账本 ⇒ 孤儿 ⇒ fail-loud」；显式写「**不得**把『不在账本』直接当孤儿」 |
| **SHOULD_FIX 3** | 回滚路径「PoC 只新增不替换」与 D9 的 **Bundle 结构体替换**矛盾 | ✅ 回滚路径**分两档**（新增型 / 替换型），替换型标明「须同步回退所有使用者与测试 ⇒ 单 commit 收口」 |
| **SHOULD_FIX 4** | Status Update 混入评审过程日志 | ✅ **压缩**：评审轮次与逐条 finding 明细移入本报告；ADR Status Update 只留**决策变更 + 取代关系**（⚠️ 仓内 `AGENTS.md` 允许过程日志落 ADR Status Update ⇒ 本次采取「压缩而非删除」） |
| **NITS 1~5** | Metadata AC 清单 6 vs 8 条不一致；状态行落后一版；「需给 X.8 追加 SU」已成过去时；「Bundle 侧字段名刻意与 `TxnBlock` 不同」表述过宽；合法性矩阵的 `REASSEMBLE && sibling_total<2` 未进 V-13 | ✅ 5 条全改（Metadata 8 条；状态行改「修订版」；X.8 改「**已追加**」；措辞收窄为「**3 个改名 + 5 个同名**」；V-13 补该 fail-loud 项） |

**critic 明确排除的项**（不作为 BLOCKER）：「ADR 需拆分」—— 决策 + 备选 + 后果约占全文 53%，实施形态已外移到真源 §4 ⇒ 自检结论（正文 > 250 行但**不是设计规格**）**成立**。

## 五 · critic 复审（第 2 轮）—— **APPROVE_WITH_CONDITIONS**（`mergeable: yes` · 0 BLOCKER）

逐条闭合判定：**BLOCKER ① / SHOULD_FIX 1 / 3 / 4 + NIT 1~5 = 10 条已闭合**；**SHOULD_FIX 2 部分闭合**（ADR 侧已统一，真源镜像 `:174`/`:199` 未同步 ⇒ 闭合缺口）。**无架构级 BLOCKER**：① 四份 SU + 取代关系表已把 `ADR-X.1`/`X.6`/`X.7`/`X.8` 全部登记；② 备选（选项 A~L）与回滚路径（两档）齐备；③ 工件内未见二义；④ 未把未决写成已决。

### 复审后剩余项的处置（全部为文本级，**不触及决策层** ⇒ 无需第 3 轮评审）

| 项 | 处置 |
|---|---|
| **SHOULD_FIX 2（真源镜像）** | 真源 `15:174`（I4）+ `15:199`（壳内入流程）同步水位例外：`handle < next_issued_` 且不在账本 = **已完成/过期**（合法迟到）⇒ **不** fail-loud；仅 `handle >= next_issued_` 且不在账本 ⇒ 孤儿 ⇒ fail-loud ✅ |
| **SHOULD_FIX（回滚字段算术）** | ADR 回滚「替换型」行改为与真源 §4.5/§4.2 **同口径**：删 `parent_id` + **改名 3 个**（`transaction_id`→`txn_handle` / `fragment_id`→`sibling_index` / `fragment_total`→`sibling_total`）+ **新增 5 个** ⇒ 身份字段共 **8** 个（原写「删 3 + 改名 1 + 新增 5」= 6 ⇒ **会丢两个 sibling 字段** ⇒ 分片/重组链断）✅ |
| **NIT（四份 SU 的修订标签）** | 「修订三」⇒「**2026-12-02 修订版**」（`grep -rn '修订三' docs/adr/ADR-X.{1,6,7,8}-*.md` ⇒ **0 命中**）✅ |
| **NIT（取代关系表 X.7 行）** | 「被取代的范围」列改为「**无**（本 ADR **不取代**其决策）」+ 并存登记说明移至「并存（不合并）」条 ✅ |
| **NIT（`ADR-X.1` 三句张力）** | 改为**生效条件三段**：① 自本修订起旧条款**不得再作为实现依据**（进入待取代状态）；② **正式取代**在 `ADR-X.20` 转已决后生效；③ 过渡期以 `ADR-X.20` V-14 为准（`ADR-X.6` 同步）✅ |

### 收口结论（修订版）

- **决策层**：oracle 2 轮 + critic 2 轮全部闭合；oracle 明确「方向无需推翻重做」，critic 明确「ADR 需拆分**不成立**」（决策+备选+后果约占全文 53%，实施形态已外移到真源 §4 ⇒ 「正文超 250 行但**不是设计规格**」的自检成立）。
- **Status**：`Proposed` → **`Accepted`**（2026-12-02 修订版）。取代关系**已随转已决生效**。
- **取代关系**：对 `ADR-X.1` / `ADR-X.6` / `ADR-X.7` / `ADR-X.8` 均已追加 `## Status Update`（正文不改）⇒ 仓库内**不再有两份互斥的现行决策**。
- **机械闸**：`gen_adr_index.py --check` ✅ · `docs_sync_check.sh --strict` ✅ · `agents_md_lint.py --all --strict` ✅ · `cep_freeze_check.sh` ✅（rc=0，**冻结面零越界得到实跑验证**；`git diff --name-only HEAD -- include/ src/ test/ configs/` 输出为空 ⇒ 本次改动只落在 `docs/` + `.rddf/`）。
- **遗留（交后续，不阻塞本 ADR）**：
  - change `cpptlm-tlm-unit-kernel` 的 **8 条 AC**（A-2/A-3/A-4/A-6/A-10/A-11/A-13/A-17）需按 V-3*/V-13~V-26 重排 + Why/Capabilities 重写 ⇒ **planner / `rdd-builder` P0**（工件归属，本 ADR 不代改）。
  - RTL Bundle 拍字段改名 + CppHDL AST 同步（`external/CppHDL` submodule）= **独立 change**。
  - 共享库单例（`cpptlm_core` STATIC→SHARED）= backlog；独立关联 token（多笔在途的壳）= **Phase 5 前置条件**。
  - `g_sub_tid{20000}` 与全局 `handle` 的合并（是否让子事务 id 改为 `handle` 派生）= 另案。

## 2026-12-16 V-14 闭环 SU（ADR-X.19 A2 落地）

- 触发：change `cpptlm-tlm-module-legacy-cleanup` 归档（删 `include/core/tlm_module.hh` + `sim_object.hh::FragmentBuffer`；A2 撤回 D2/D2b、不恢复 `g_sub_tid`）。
- 落盘：`ADR-X.20` Verification V-14 checkbox `[ ]→[x]` + 2026-12-16 SU（记 V-14 仓级② 闭环；并记 `ADR-X.7` 2026-12-16 SU 已退役 `g_sub_tid{20000}` B 空间，取代正文 `:288/:303` 的「并存登记」历史表述）。
- 证据：`.rddf/reviews/cpptlm-tlm-module-legacy-cleanup-verify.md` · 实现 commit `f76e1852`。
- 无 BLOCKER；属实施事实回填/闭环，不改 D1~D9 决策。

