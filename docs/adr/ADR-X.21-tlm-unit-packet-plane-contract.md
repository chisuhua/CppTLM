# ADR-X.21: TlmUnit 外部 Packet 平面契约（复用装配 + 边界硬化）

## Status

2026-12-03 · oracle 一审 REJECT→修订 · oracle 复审 APPROVE_WITH_CONDITIONS · critic APPROVE_WITH_CONDITIONS · 0 BLOCKER · 审稿报告 `.rddf/reviews/ADR-X.21.md`；2026-12-16 判据 11/11 全勾 + D2 payload_type 落地 + V-3f/PPR-18 闭环 + user 显式 Accept 裁决（残余限制逐条承接见 2026-12-16 SU） — Accepted

> ⚠️ **状态行书写约束**（机械闸 `scripts/docs/gen_adr_index.py`）：状态源 = `## Status` 之后首个非空行，判定取该行中词表命中的**最后一个** ⇒ 状态词必须放在行尾；后续说明不得再出现 `Accepted`/`Proposed`/`已签发`/`已实施`/`已确认`/`起草中`/`部分实施`/`提案`/`待确认` 等词。

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: 无（新增决策）。承接 `ADR-X.20`（`TlmUnit` 事务层内核）与设计目标 `docs/architecture/16-tlm-unit-subtopology-system-design.md`。
- **关联 change**: `backlog: cpptlm-tlm-unit-subtopology`（待 planner 立项；本文为其 D2 前置）
- **AC 映射**: V-1~V-8 为前瞻判据；立项后回填 change AC 编号。
- **审稿报告**: `.rddf/reviews/ADR-X.21.md`（oracle 2 轮 + critic 1 轮 · 0 BLOCKER · findings 已逐条处置）
- **序号说明**: `ADR-X.20` 已用；本 ADR 取 `X.21`（不重编号）

---

## Context（背景与问题）

### 事实基础（读码实测）

| # | 事实 | 位置 |
|:--:|---|---|
| F-1 | `MasterPort`/`SlavePort` 是 **`Packet*` 端口**；`recv` final → `recvResp`，`sendReq` → `send` | `include/core/master_port.hh:41-65` |
| F-2 | `PortPair` 绑定 `SimplePort`；`SimplePort::send` **同步**把 `Packet*` 递到对端 `recv`（不做延迟调度） | `include/core/simple_port.hh:46-63` |
| F-3 | Step 5/6 经 `ConnectionResolver` + `PortManager` + `findInternalPath` 解析 `connections[]` 并建 `PortPair` ⇒ **既有 Packet 装配路径** | `src/core/module_factory.cc:711-788` |
| F-4 | Step 6 端点缺失 ⇒ **`DPRINTF(WARN) + continue`**；未解析端点还会落入 **wildcard 分支自动建默认端口** | `src/core/module_factory.cc:781-785,733-738,762-767` |
| F-5 | `latency` 按连接解析并 `setDelay`，但 `SimplePort::send` 不读 `delay_cycles`；`getDelay` 仅可视化消费 | `module_factory.cc:605,678,777`；`topology_dumper.hh:177` |
| F-6 | `ChStreamInitiatorPort`/`ChStreamTargetPort` 是 `MasterPort`/`SlavePort` 子类；Step 7a 把 ChStream 端口 **mirror 进 `PortManager`**（`req_in`/`req_out`/...） | `chstream_port.hh:17,56`；`module_factory.cc:861-874` |
| F-7 | `ExposedPortConfig` 的 JSON 键为 `internal`/`external`；Step 7c 按四类后缀 + 顶层 ChStream 对端接线，非四类/非顶层对端/双 exposed ⇒ 硬错误 | `sim_module.hh:26-29,257-291`；`module_factory.cc:1399-1519` |
| F-8 | `PortManager` 有 `mirrorExisting{Downstream,Upstream}Port`（注册既有成员）与 `add{Up,Down}streamPort`（**新建**端口对象） | `include/core/port_manager.hh:162,179,200-204` |
| F-9 | `PacketPool::acquire/release` + 两次 `reset`（reset 清 extension） | `packet_pool.hh:62-87,138-160` |
| F-10 | `connections[]` 消费者 ≥6（Step 5/6/7b/7c、`topology_dumper`、`cpptlm/visualization/topology.py:148,172`、`cpptlm/library/standard.py:13`） | 同左 |
| F-11 | `TlmUnit` 未注册 `ModuleFactory`、无生产装配 | `include/core/tlm_unit.hh` |
| F-12 | `ADR-X.20` D4「跨 `TlmUnit` deep copy」、D3「`TxnBlock` 入账本」、V-20「发送失败 fail-loud」 | `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` |

### 问题

设计目标 doc16 要把 `TlmUnit` 外部做成 Packet 端口、内部包 ChStream Bundle。`connections[]` **不是单平面**：它按解析结果在 Step 6（`PortManager` 名字）/Step 7b（ChStream 数字索引）/Step 7c（exposed 标签 + 四后缀）间分流。由此产生六个未定契约（D2 前必须钉死）：

1. **是否新造连接键/端口族**（既有已是 Packet 平面；新键让 ≥6 消费者失明）。
2. **失败路径**：Step 6 是 WARN+continue、未解析会落入 wildcard 建默认端口。
3. **成功路径**：Step 7a mirror 使「TlmUnit Packet ↔ ChStream Bundle」两端都能解析 ⇒ 跨平面直连被静默建成，无守卫。
4. **Step 7c 分流**：D7 祝福的「宿主 exposed → 子 TlmUnit 端口」在 Step 7c 会被四后缀/顶层对端规则硬错误判死。
5. **时序**：`latency` 解析但不调度。
6. **所有权/背压/发送失败**：边界 `Packet*` 谁拥有、何时回收、`send` false 如何处理。

---

## Decision（决策）

**D1 — Packet 平面复用既有装配路径；⛔ 不新增 `packet_connections` 键。**
唯一 Packet 连接机制 = `connections[]` + Step 5/6 + `PortPair`。既有已是 Packet 平面（F-1/F-2/F-3）；新键让可视化/校验/发射器失明（F-10）。`latency` 等既有字段语义不变。

**D2 — `TlmUnit` 外部 Packet 端口 = `MasterPort`/`SlavePort` 薄子类；⛔ 不建第三端口族。**
新增 `TlmUnitPacketPort`（initiator/target），复用 `PortManager` 注册 + `PortPair` 绑定；边界 `send/recv` 校验 `TxnBlock` 与 `payload_type`，越界 ⇒ `TlmUnitBoundaryError`。不继承 `ChStreamModuleBase`、不走 `StreamAdapter`。
⚠️ **命名约束**：`TlmUnit` 端点禁纯数字端口名（与 Step 7b 索引语法消歧）；**类型判定先于**后缀/索引解释。

**D3 — `TlmUnit` 端点的唯一判定与失败处理（失败路径）。**
判定点 = **复用 Step 7c 的 `classify_endpoint`**（唯一实现，禁平行检查），扩展它识别 `TlmUnit` 端口。凡 `connections[]` 端点解析为 `TlmUnit` 端口，或端点所属模块声明为 `TlmUnit` 但名字未解析（含**裸名无端口**、拼错）⇒ 该连接**必须**走 TlmUnit Packet 规则：成功解析则按 D3b 平面守卫；失败 ⇒ **硬错误**，⛔ **不得**落入 Step 6 wildcard（`add{Up,Down}streamPort`，F-4）或 Step 7c 四后缀路径。非 `TlmUnit` 端点保持 Step 6 `WARN+continue` 与 Step 7c 既有规则（零回归）。

**D3b — 平面兼容守卫（成功路径）。**
装配期任一端解析为 `TlmUnitPacketPort`、另一端为 `ChStream*Port`（**含 Step 7a mirror 端口**，F-6）⇒ **硬错误**。即「`TlmUnit` Packet ↔ ChStream Bundle 直连」一律拒绝，与 doc16 V16-2 同口径。**这是 D3（失败路径）的另一半**，两者缺一不可。

**D4 — 时序：D2 保持同步投递；`TlmUnit` packet connection 禁非零 `latency`。**
`SimplePort::send` 同步语义（F-2）在 D2 不变。`TlmUnit` packet connection 上 `latency != 0` ⇒ 装配期 **fail-loud**。⚠️ **检查点**：将 `classify_endpoint` 提取为共享函数并**前置到 Step 5 去重循环内** —— 对每条**原始** connection 先做 TlmUnit 分类，再对 TlmUnit 连接检查 `latency`，**早于去重「首条胜出」**，避免被去重副本逃逸（现行去重 `module_factory.cc:594-620` 物理上先于 Step 6 分类 `:711-767`，故不可写成「Step 6 分类后 ∧ Step 5 去重前」）。经 `EventQueue` 调度 = 独立 backlog，不在本 ADR 裁决。⚠️ 非 TlmUnit Packet 连接的 `latency` 惰性（F-5）**有意保留**，登记为已接受债务（见 Consequences）。

**D5 — 所有权/回收：跨 `TlmUnit` 边界一律 deep copy；入向/出向分离。**
- **入向（receive）**：接收方拥有入向 Packet；边界复制所需内容（`TxnBlock` → 账本，`ADR-X.20` D3；payload → 内部），处理完**释放入向 Packet**（对齐 `ADR-X.20` F-4 秒回收）。
- **出向（send）**：跨边界**一律以副本出向**（`clone_for_split()`，承接 `ADR-X.20` D4「跨 TlmUnit 一律 deep copy」）；`send` 成功 ⇒ 副本所有权转移给对端；`send` 失败 ⇒ **发送方释放**未送达副本（见 D6）。
- **本地始发**：单元**自己新建**的原始 Packet（非入向、非出向副本）由**始发方**负责 `release`（消费/转发/失败均同）。
- **访问约束**：发送方 `send` 返回后不得再访问原始 `Packet*` **及其 payload 数据指针等别名**。
- ⇒ **不存在「原包转发不复制」**：每个边界入向原包由接收方释放、出向以副本发出；`TxnBlock` 不借 extension 跨 `release` 存活。

**D6 — 背压/发送失败：`send` 返回 false ⇒ `TlmUnitBoundaryError`（fail-loud）。**
不重试、不静默丢弃；错误路径所有权按 D5「出向失败 ⇒ 发送方释放」。与 `ADR-X.20` V-20 同口径。

**D7 — 端口声明 = 类型级 C++；注册用 mirrorExisting；JSON 只负责暴露与连接。**
`TlmUnit` 子类在 C++ 声明 `MasterPort`/`SlavePort` 成员，用 **`mirrorExisting{Downstream,Upstream}Port`**（F-8）注册**既有成员**——⛔ **禁止** `add{Up,Down}streamPort`（会新建对象，边界校验落空）。JSON 经 `outputs[].internal`/`inputs[].internal`（F-7）+ `findInternalPath` 暴露，经 `connections[]` 连接。⛔ 无 `packet_ports` 键。`TlmUnit` 作为宿主允许自带 `outputs`/`inputs` 再暴露孙层。⚠️ **层数口径**：`ADR-X.15` 的「多层暴露一律硬错误」仅约束 **Step 7c ChStream 路径**；`TlmUnit` Packet 分支的层数由 D2 change design 定义，**本 ADR 不承诺多层**，V-3f/V-3g 仅覆盖单层（多层若实现则另补判据）。

**D7b — Step 7c 的 TlmUnit 分流。**
exposed 端点解析到 `TlmUnit` 内部 Packet 端口时，⛔ **不得**走「四类后缀 + 顶层 ChStream 对端」路径；应**路由到 Packet 接线**（扩展 Step 6 嵌套解析或新增 TlmUnit 专用分支）。判定复用 `classify_endpoint`（D3）；**TlmUnit 分流先于** Step 7c 硬错误 ④/⑤ 判定；与硬错误 ①（声明 exposed 但标签未声明）**复用同一判定，不双实现**。

**D8 — 范围与冻结。**
不改 ChStream 既有路径；不改 `ADR-DGPU-08` §2.4 的 4 个冻结头；`PcieEndpointIP` 放开走独立治理（`ADR-X.20` D7/D8）；`StreamingMultiprocessorTLM` 保持叶子。蓝图契约属 doc16 §3.3，不在本 ADR。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 复用 `connections[]` + `MasterPort`/`SlavePort` 薄子类 + 平面守卫** | ✅ **采用** | 既有已是 Packet 平面（F-1/F-2/F-3/F-6）；工具链零改动（F-10）；只补失败/成功两侧守卫 |
| **B. 新增 `packet_connections` 键 + 第三端口族** | ❌ 不采用 | 双真源；≥6 消费者失明（F-10）；仍解决不了 Step 7c 分流 |
| **C. 复用 `connections[]`，把 Step 6 全端点严格化** | ❌ 不采用 | 破坏既有 `WARN+continue`/wildcard 语义（F-4）⇒ 零回归失守；严格化只应限 TlmUnit 端点（D3） |
| **D. 同步投递 + 接受 `latency` 但不调度** | ❌ 不采用 | 静默假承诺（F-5） |
| **E. 实现 `EventQueue` 调度以支持延迟** | ⏸ 延后 | 与 `ADR-X.20` D5 时间层耦合 ⇒ 独立 backlog；D2 先禁非零 `latency` |
| **F. 在 Step 7c 内隐式支持 TlmUnit（不写进 ADR）** | ❌ 不采用 | Step 7c 语义与 Packet 平面互斥，隐式实现 ⇒ planner 契约缺块、D2 返工 |

---

## Consequences（后果 / 代价）

### 正面

- 复用既有 Packet 装配 ⇒ 可视化/校验/发射器零改动即可见 Packet 连接（F-10）。
- 失败路径（D3）+ 成功路径（D3b）双侧守卫 ⇒ 跨平面直连、wildcard 默认端口、裸名均被封死。
- Step 7c 分流（D7b）⇒ 宿主 exposed 子 TlmUnit 端口的接线不再被四后缀规则判死。
- 边界 fail-loud + 入向/出向所有权分离 ⇒ 事务不静默蒸发、错误路径不泄漏、无跨回收 UAF。
- 端口声明类型级 + mirrorExisting ⇒ 无「类型声明 vs JSON 键」两真源、无「成员端口 vs 注册端口」两对象。

### 负面 / 代价

- `TlmUnit` 端点类型判定 + 平面守卫 + Step 7c 分流均需扩 `classify_endpoint`（装配期一次性开销）。
- D4 禁非零 `latency` ⇒ 想在 Packet 平面配延迟的用户在 D2 阶段不可用，需等事件调度 backlog。
- **已接受债务**：非 TlmUnit Packet 连接的 `latency` 仍为惰性（F-5），本 ADR 不改其行为，登记待独立 change。
- D5「发送方 send 返回后不得访问」是**契约约束**，机器不可完全强制 ⇒ 依赖测试 + ASan + code review。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 类型判定错误 ⇒ 非 TlmUnit 端点被误严格化，破坏零回归 | D3 白名单/类型判定 + V-4 |
| R2 | 跨平面「成功路径」直连被静默建成 | D3b 平面守卫 + V-3e |
| R3 | 宿主 exposed 子 TlmUnit 被 Step 7c 判死 | D7b 分流 + V-3f |
| R4 | 成员端口误用 `add*` 注册 ⇒ 两个对象、边界校验落空 | D7 强制 mirrorExisting + V-2 |
| R5 | `latency` 检查被 Step 5 去重副本逃逸 | D4 检查点固定在分类后、去重前 + V-5 |
| R6 | 入向原包未释放（泄漏）/ 出向成功后误 release（UAF）/ 出向失败包未释放（泄漏） | D5 入向/出向分离 + V-7 ASan/`current_usage` |
| R7 | 冻结面被误扩大 | D8 |

### 回滚路径

D1~D7b 全为**新增/硬化**（新端口子类 + 新增检查 + Step 6/7c 扩展分支），单独 revert 即回到现状，无数据迁移，不与既有 ChStream 路径共享可回滚单元。

---

## Verification（可勾选验收判据）

> **判据回填（2026-12-07 · architect）**：依据 `cpptlm-tlm-unit-subtopology` 归档验收（`.rddf/reviews/cpptlm-tlm-unit-subtopology-verify.md`，AC-1~AC-14 PASS，**AC-6 附 worktree 环境例外**）。映射：V-1←AC-1 · V-2←AC-2 · V-3←AC-3 · V-3e←AC-4 · V-3g←AC-5 · **V-3f 待补**（AC-5 的成功主证据 PPR-11 只覆盖双 exposed = V-3g；混合形态 `hostA.ext_a → unitB.pkt_in` 未专测）· V-4←**AC-6**（直接证据 PPR-05，`test/test_tlm_unit_packet_plane.cc:296`）· V-5←AC-7 · V-6←AC-8 · **V-7 附 ASan 归因**（UAF=0；1808B/8 allocs 为失败装配路径的 `PortManager` 端口 ⇒ 归 C1）· V-8←AC-9 · 环检测义务（X.18 V-14）←AC-10（⚠️ C2 将把 PPR-13 的 WHEN 收窄为同方向）。⚠️ 本 ADR 仍 **Proposed** —— 判据回填 ≠ 决策转 Accepted（后者由 architect 另行评估）。

- [x] **V-1**（D1）：仓内配置/schema **不出现** `packet_connections`；Packet 连接全部走 `connections[]`。
- [x] **V-2**（D2/D7）：`TlmUnitPacketPort` `static_assert(std::is_base_of<MasterPort/SlavePort, ...>)`；端口经 `mirrorExisting*` 注册（禁用 `add*`）；⛔ 无平行第三端口族。
- [x] **V-3**（D3 · 失败路径）：端点解析为/声明为 `TlmUnit` 但未解析（含裸名、拼错）⇒ 装配 **硬错误**；不落入 wildcard/7c。
- [x] **V-3e**（D3b · 成功路径）：构造 `unitA.pkt_out -> xbar.req_in[0]`（两端均能解析）⇒ 装配 **硬错误**（跨平面守卫）。⚠️ 守卫评估点在 Step 7a mirror 之后（mirror 端口彼时才存在）；若该用例先被 D3 失败路径截获，结论同为硬错误。
- [x] **V-3f**（D7b）：宿主 exposed 子 `TlmUnit` 端口 ↔ 兄弟 `TlmUnit` ⇒ 装配**成功**（不走四后缀/顶层对端规则）。⚠️ **待补用例**：混合形态 `hostA.ext_a → unitB.pkt_in` 未专测（AC-5 的成功主证据 PPR-11 只覆盖双 exposed = V-3g）。
- [x] **V-3g**（D7b）：**双 exposed** 子 `TlmUnit` 端口互连 ⇒ 装配**成功**（TlmUnit 分流先于 Step 7c 硬错误⑤「两端都 exposed」）。
- [x] **V-4**（D3 · 零回归）：非 `TlmUnit` 端点缺失 ⇒ 仍 `WARN+continue` + wildcard（既有配置跑通）。
- [x] **V-5**（D4）：`TlmUnit` packet connection `latency != 0` ⇒ fail-loud；检查点分类后、去重前；`latency == 0` 正常。
- [x] **V-6**（D6）：`TlmUnitPacketPort::send` 返回 false ⇒ 抛 `TlmUnitBoundaryError`；未送达 Packet 由发送方 release（无泄漏）。
- [x] **V-7**（D5）：入向原包处理完释放；出向一律 `clone_for_split()` 副本；出向成功所有权转移、失败发送方释放；ASan 无 UAF/泄漏 + `PacketPool::current_usage()` 归零；`TxnBlock` 不借 extension 跨回收存活。⚠️ **ASan 归因**：UAF=0 成立；`[tlm_unit][packet-plane]` 的 1808 B / 8 allocs 为**失败装配路径**的 `PortManager` 端口（`core-consolidation-verify` §八 F-3）⇒ **归 C1**，非 D5 包所有权问题。
- [x] **V-8**（D2/D5）：`TxnBlock` 8 字段经边界往返逐字段相等。

---

## 关联

- **承接**：`ADR-X.20`（D1/D3/D4/D5-R4/D7/D8）；设计目标 `docs/architecture/16-tlm-unit-subtopology-system-design.md`（§3.2/§3.5）。
- **复用（不改）**：`ADR-X.15`（SimModule 暴露端口 `outputs[].internal` + `findInternalPath` + Step 7c 分类）。
- **相邻**：`ADR-X.19`（`TLMModule` 清退，D6）。
- **冻结面**：`ADR-DGPU-08` §2.4 / `ADR-CEP-07`。
- **真源**：`docs/architecture/15-tlm-unit-architecture.md`、`16-tlm-unit-subtopology-system-design.md`。

## Status Update

- 2026-12-03 起草；oracle 一审 REJECT（BLOCK-1 跨平面成功路径无守卫 / BLOCK-2 Step 7c 判死宿主 exposed 子 TlmUnit）⇒ 修订新增 D3b/D7b + V-3e/V-3f + D5 入向/出向所有权 + D4 检查点；oracle 复审 APPROVE_WITH_CONDITIONS（D4 措辞已修 + V-3g）；critic APPROVE_WITH_CONDITIONS · 0 BLOCKER ⇒ SHOULD_FIX/NITS 逐条处置（详见 `.rddf/reviews/ADR-X.21.md`），Status 推进为 Proposed。
- **2026-12-04 · 登记装配期环检测义务（由 `ADR-X.18` V-14 触发；本 ADR 正文不改）**：
  - **缺口**：本 ADR 的 D3/D3b 只裁决「端点**能否解析**」与「两端**是否同平面**」，**未**裁决「`TlmUnit` 出向图**是否成环**」。⇒ 结合本 ADR **D4** 定 Packet 平面为**同步投递**（`include/core/simple_port.hh:57-63` 的 `send` 直调对端 `recv`、`delay_cycles` 不参与调度），一旦 `connections[]` 里出现 `unitA → unitB → unitA`，一笔事务会**无界递归至栈溢出崩溃**，⛔ **不是 fail-loud**、不可诊断（与 D6「`send` false ⇒ `TlmUnitBoundaryError`」的意图直接背离：事务静默消失变成了进程静默崩溃）。
  - **义务（本 ADR 的 D2 change 必含项）**：装配期 SHALL 对**解析为 `TlmUnit` Packet 端点的出向图**做**环检测**，命中 ⇒ **硬错误**并输出环路径。判定复用 `classify_endpoint`（D3 的唯一实现），⛔ 不得另起一套 `TlmUnit` 识别逻辑（违反 D3「禁双实现」）。
  - **归属**：属**装配面**，故落在本 ADR 的 D2 change design，⛔ 不在 `ADR-X.18`（codec 面）实施；`ADR-X.18` 的 B-1 只负责**提出**该义务并以其 V-14 作收口闸。
  - **过渡纪律**：D2 落地前，PoC 的 3 单元手工接线拓扑 SHALL 经**人工确认无环**并记入审稿报告（依据：PoC 不经 `ModuleFactory`，见 doc17 裁决 1）。
  - ⛔ **不采纳运行时深度守卫**（`Packet::hop_count` 阈值）作为替代：其理由与**重新考虑的条件**登记在 `ADR-X.18`「范围排除与取舍记录」E-1 —— 简言之：合法深拓扑与环在「跳数」单维度上不可区分，且阈值取值本身需独立裁决。⇒ ⚠️ 若将来拓扑装配开放给用户自写 JSON，该备选 SHALL 重议。
  - ⚠️ **不改变**：本 ADR D1~D8 的决策内容、Verification V-1~V-8 判据集合、Proposed 定位与其既有回滚路径。
- **2026-12-06 · 外部 Packet 平面改「注册投递」（`cpptlm-tlm-unit-core-consolidation` M1 落地；**本条只更新「后果」与口径细化，不改 D1~D8 决策内容**）**：
  - **D4 口径保持（关键消歧）**：D4 定的 Packet 平面为**同步投递**，指的是**投递动作**本身仍在**同一 `send` 调用**内完成（`SimplePort::send` → 对端 `recv` → `recvReq` **即时入队**）；本次变更延后的只是**处理**（消费发生在接收方**下一拍**的 `tick()` 开头）⇒ **D4 的「同步投递」语义不变**，D4 的 `latency != 0` fail-loud 检查点（分类后、去重前）亦**不变**。
  - **成环「后果」更新**：本 ADR 2026-12-04 SU 登记的「同步投递 ⇒ 成环无界递归 ⇒ **栈溢出**」这一**后果**描述**不再成立** ⇒ 成环改为**队列增长 / livelock**（可诊断）。⛔ **环检测义务本身不变**（2026-12-04 SU 登记的「D2 change 必含项」原样保留）。
  - **环检测的覆盖范围（分述，⛔ 不作过度概括 —— 不得写成「义务已落地」）**：
    - **机制**：`src/core/module_factory.cc` 的装配期三色 DFS 已实现（节点 = 端口 `getOwner()`；边 = `port_pairs_` 中含 `TlmUnitPacketPort*` 一侧、且**两端 owner 均非空**的 `PortPair`；命中回边 ⇒ `fail_hard` + 确定性环路径）。
    - **覆盖**：该机制只对「**经 `ModuleFactory` 装配**」且「其 `TlmUnitPacketPort*` 由具体子类创建且 `getOwner()` 非空」的拓扑**生效**。⚠️ 实测：core 的 `TlmUnit` 基类**不创建**任何 `TlmUnitPacketPort*`（工厂只从 `PortManager` 取**已注册**端口），全仓唯一的 `TlmUnit` 派生类是 `poc::PocTlmUnit` ⇒ 当前**无**经工厂装配的 `TlmUnit` Packet 边可供该检测遍历。
    - **PoC 不在覆盖内**：PoC 走**手工 `PortPair`**、不经 `ModuleFactory`、其类不进注册表 ⇒ 2026-12-04 SU 的**过渡纪律「PoC 拓扑 SHALL 经人工确认无环」对 PoC 仍然有效**（已记于 `.rddf/reviews/15-tlm-unit-architecture.md`）。
    - **M1 的 `owner=this`**：PoC 端口构造时传 `owner=this` ⇒ 使其**具备**被该机制纳入的前置条件；⛔ 但 PoC 不经工厂 ⇒ **当前不改变覆盖范围**（不得据此声称覆盖已扩展）。
    - ⚠️ **生产壳无活性看门狗**：PoC 的看门狗（`PocTlmUnit::kWatchdogTicks`）是**夹具内**机制 ⇒ 未被环检测覆盖的成环在生产中表现为**静默的队列增长**（不 fail-loud）—— 这正是 D2 change 必须带上环检测的理由。
  - **D5 所有权口径保持 + 转移时点细化**：入向原包由**接收方**释放（core `tlm_unit::PacketReleaseGuard`，唯一真源）；出向一律 `clone_for_split()` 副本；`send` **恒消费**原包（成功 / 校验失败 / 投递失败**三路径一致**）⇒ 调用方 ⛔ 不得再 release。⚠️ **所有权在「入队成功时」转移** ⇒ 端口 `recvReq` 校验抛（**未入队**）时，包**仍属发送方**（由发送方释放）；此为**时点细化**，不改 D5 的入向/出向分离口径。
  - ⛔ **不改变**：本 ADR D1~D8 的决策内容、Verification V-1~V-8 判据集合、Proposed 定位与既有回滚路径。
- **2026-12-07 · 「方向 = 端口声明属性」登记为 D7 的延伸（由 `ADR-X.22` 2026-12-07 SU 的方向裁决触发；**本 ADR 正文不改**）**：
  - **D7 延伸**：D7 定「端口声明 = 类型级 C++；注册用 mirrorExisting；JSON 只负责暴露与连接」⇒ **方向**同属端口声明面 ⇒ 端口级 C++ 方向属性（**initiator/master 侧**端口构造期声明「其在唯一 `PortPair` 上**发起**的是请求还是响应」；物理 pair **仍双向可流** ⇒ 属性**只**决定该 pair 的边进哪个方向子图；正口径见 `ADR-X.22` 2026-12-07 SU 的方向属性 4 条）是 D7 的**延伸**，⛔ **不新增 JSON 键**、⛔ **不改 `connections[]` 形状** ⇒ 本 ADR **D1**（⛔ 无 `packet_connections` 键）与 **D4**（`latency` 检查点：分类后、去重前）**均不变**；F-10 的「`connections[]` 消费者 ≥6」**不受影响**（消费者看到的条目形状零变化）。
  - **用途限定**：仅装配期结构标注（喂 `ADR-X.22` D7 的方向子图判环）⇒ ⛔ 绝不用于推导 / 覆盖 `Packet::type`（`ADR-X.18` D1 唯一运行时真源）。
  - **残余风险（已接受债务）**：端口层**不做**方向校验 —— `TlmUnitPacketPortTarget::recvReq`（`include/core/tlm_unit_packet_port.hh:123-131`）只在「请求型包 + handle == 0」时拒，**`PKT_RESP` 带非零 handle 可通过**；`TlmUnitPacketPortInitiator::recvResp`（`:67-76`）对称 ⇒ 方向校验**只在 codec 的 `require_direction`**（`include/core/tlm_unit_codec.hh:93`，调用点 `:123` 请求解码 / `:152` 响应解码）⇒ **绕过 codec** 的单元，其方向标注错误**不被运行时抓**（仅在装配期作为结构标注被检查）⇒ 显式登记为已接受债务。
  - **与 D7「成员端口 vs 注册端口不两对象」纪律一致**：方向属性加在**既有成员端口的声明**上，⛔ 不引入新端口对象 ⇒ D7 的 mirrorExisting 纪律**不变**（`ADR-X.23` D1 的 mirror 面归属亦**不变**）。
  - ⛔ **不改变**：本 ADR D1~D8 正文、Verification V-1~V-8 判据集合、2026-12-04 / 2026-12-06 两条 SU、Proposed 定位与既有回滚路径。
- 2026-12-07 · **实施进度登记（subtopology 归档）**：`cpptlm-tlm-unit-subtopology` 已归档（2026-12-05，AC-1~AC-14 PASS，**AC-6 附 worktree 环境例外**）⇒ 其实现覆盖本 ADR 的 **V-1~V-8 中的 10 条**（⚠️ **V-3f 待补混合形态用例**）与环检测义务 ⇒ Verification 已按 AC 映射回填勾选（见该段段首「判据回填」注；判据集合**零变更**，只更新状态）。⚠️ 本 ADR 仍 **Proposed** —— 转 Accepted 前置 = 判据全勾 + **D2 `payload_type` 落地** + 无残余限制条件。⚠️ **spec↔实现漂移**：`openspec/specs/tlm-unit-packet-plane/spec.md:24` 的 `tlm-unit-packet-port` 写「SHALL 校验 `TxnBlock` 与 `payload_type`」，实现为零（`include/core/tlm_unit_packet_port.hh` 无 payload_type API）⇒ 需 delta spec MODIFIED 载体（`openspec/specs/**` 不在 architect 写集）。

- **2026-12-15 · 覆盖补全回填（实施事实；无决策变更）**：回填 `V-3f` —— 新增用例 `V-3f: 混合形态 hostA.ext_a → unitB.pkt_in 装配成功`（`test/test_tlm_unit_packet_plane.cc`，`[tlm_unit][packet-plane][v3f]`），验证宿主 exposed 子 TlmUnit 端口 ↔ 兄弟顶层 TlmUnit Packet 端口装配成功且两端 `isBound()`。

- **2026-12-16 · M4 边界校验单一入口 —— D2 校验落点迁至 codec（实施事实；无决策变更）**：change `cpptlm-tlm-unit-m4-boundary-single-entry` 修正了 D2 条款「边界 `send/recv` 校验 `TxnBlock` 与 `payload_type`」的**落点**读法：端口薄子类（`TlmUnitPacketPortInitiator/Target`）只负责**投递 + 所有权**（`send` clone/消费原包/失败 `check_send_result` fail-loud；`recvReq`/`recvResp` 入队即转移所有权，不做 payload/`TxnBlock`/方向/`payload_type` 校验）；边界校验唯一入口 = codec `decode_external_request` / `decode_external_response`，固定序 **空包 → 事务类型 → payload 存在性 → 方向（`require_direction`）→ `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册 → `validate_block`**（ingress 模式仍自动分配 handle 且保留既有 `type_id`/`len`）。`tlm-unit-packet-plane` main spec 两 requirement（`tlm-unit-packet-port` / `tlm-unit-packet-ownership`）已以 `## MODIFIED` delta 合并；`ADR-X.18` D2 顺序句同日 SU 同步；V-20 生产调用点（`send` 内 `check_send_result`）已落地。⛔ 不改变 D1~D8 决策内容、Verification 判据集合与 Proposed 定位。证据：`openspec/changes/archive/2026-12-16-cpptlm-tlm-unit-m4-boundary-single-entry/` · `.rddf/reviews/cpptlm-tlm-unit-m4-boundary-single-entry-verify.md`。

- **2026-12-16 · PPR-18 闭环 + 判据全勾 → 转 Accepted 前置评估（实施事实；**Status 仍 Proposed，待 user 显式 Accept 裁决**）**：
  - **PPR-18 两方向子图分别报出已闭环**：提交 `684feea6` 将 `src/core/module_factory.cc:2411-2430` 改为两桶（Request → Response）各取至多一个 witness 后统一失败（不再首环 `fail_hard` + immediate return）；`test/test_tlm_unit_directional_cycle.cc` 的 `DC-B9`（两不相交环分别报出）+ `DC-B9b/c/d`（同桶双环/仅请求/仅响应）全绿，决定性变异 M1/M3 已验。`ADR-X.22` 2026-12-11 SU 的「PPR-18 当前未满足 / 阻塞 X.21 Accepted」由本条 supersede。证据：`.rddf/reviews/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report-verify.md`。
  - **Verification 实为 11 行全勾**（V-1 / V-2 / V-3 / V-3e / V-3f / V-3g / V-4 / V-5 / V-6 / V-7 / V-8；历史文字「10 条」为旧计数，不改写）；**D2 `payload_type` 已由 M5 + M4 落地**（校验落点统一到 codec，见同日 M4 SU）；**V-3f 混合形态**已于 2026-12-15 补测（`test_tlm_unit_packet_plane.cc` 的 `V-3f`）；V-7 的 1808B/8 allocs 泄漏由 C1（`cpptlm-port-manager-ownership-lifetime`）归零。
  - **转 Accepted 前置的既有残余限制承接（⛔ Accepted ≠ 全部限制解除；不得删除/淡化）**：① D4 禁非零 `latency` ⇒ 想配延迟的用户在 Packet 平面不可用（事件调度 backlog）；② 仅承诺**单层 exposed**（V-3f/V-3g 单层，多层无已批准路径）；③ 方向校验只在 codec `require_direction`（端口层不做方向校验，绕过 codec 的单元不被运行时抓 —— 已接受债务）；④ per-layer 环检测不覆盖**跨层环**与 `on_assembled()` 代码级转发（X.22 D7 范围外）；⑤ 生产壳无活性看门狗（PoC 夹具内机制，未被环检测覆盖的成环表现为队列增长）；⑥ 非 TlmUnit Packet 连接的 `latency` 仍为惰性（F-5，已接受债务）。
  - **Status 处置**：本 SU 当时不改 Status。按 `ADR-X.22` / `ADR-X.24` 先例，`Proposed → Accepted` 需 **user 显式 Accept 裁决**；前置已实质满足，待裁决落盘后由 architect 改 `## Status` 行末词为 `Accepted` 并同步 ADR 索引 / `ADR-X-SUMMARY.md` / 相关真源引用。⛔ 本 SU 不宣称已完成转 Accepted。
- **2026-12-16 · user 显式 Accept → Status 转 Accepted（无决策变更）**：user 确认按建议顺序推进并批准本 ADR 收尾；本 ADR `## Status` 行末词由 `Proposed` 改为 `Accepted`。转 Accepted 前置（11/11 判据 + D2 `payload_type` 由 M5+M4 落地 + V-3f 混合形态 + PPR-18 闭环 + V-7 泄漏由 C1 归零）见上一条 2026-12-16 SU；上一条列出的 **6 条既有残余限制 / 已接受债务原样保留**（⛔ `Accepted` ≠ 限制全消，逐条承接见上一条）。同步 `docs/adr/README.md`（机械索引）、`docs/adr/ADR-X-SUMMARY.md`、`docs/architecture/{15,16,17}-tlm-unit-*.md` 的状态引用。

- **2026-12-20 · `ADR-X.25` 实施同步（D7 单层限制在 TlmUnit Packet 平面解除；D3 零回归；append-only · 不改决策文本）**：
  - **触发**：`ADR-X.25` 6 change 实施落地（`cpptlm-tlm-unit-general-resolver` / `cpptlm-tlm-unit-root-cycle-detection`）。
  - **SU 条款**：① D7 单层 exposed 限制在 **TlmUnit Packet 平面**解除 —— 唯一递归端点解析器支持任意深度 `instance_path.port_label` + `outputs`/`inputs` 递归别名（深度上限常数 32，超限硬错误）；非 TlmUnit 既有 exposed 单层上限与 D3 `WARN+continue`/wildcard/数字索引语义**保持不变**（V25-9 零回归）；② D4 `latency == 0` 保持（仅 TlmUnit 端点装配期硬错误）；③ 环检测图节点粒度/方向来源/逻辑转发边以 `ADR-X.25` D25-4 为准（main spec `tlm-unit-packet-plane` 由 `root-cycle-detection` delta 正文级 MODIFIED）；`detect_cycle` 公开纯函数形态不变。
  - **不改**：本 ADR D1~D7 决策文本与 Status（Accepted）；`tlm-unit-endpoint-classification` 主 spec 不动（零回归）。
  - **关联**：`ADR-X.25` · main spec delta `openspec/changes/cpptlm-tlm-unit-general-resolver/specs/` + `cpptlm-tlm-unit-root-cycle-detection/specs/`。
