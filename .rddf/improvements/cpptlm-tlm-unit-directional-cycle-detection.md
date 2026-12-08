---
name: cpptlm-tlm-unit-directional-cycle-detection
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.22
  - ADR-X.21
  - ADR-X.18
来源: 决策源 `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 2026-12-07 `## Status Update`（Proposed · oracle 2 轮 + critic 1 轮 · 0 BLOCKER）+ `ADR-X.18` / `ADR-X.21` 同日 SU
生成时间: 2026-12-07
状态: "✅ **已完成并归档**（2026-12-08 归档 · openspec/changes/archive/2026-12-08-cpptlm-tlm-unit-directional-cycle-detection；15/15 AC PASS，见 .rddf/reviews/cpptlm-tlm-unit-directional-cycle-detection-verify.md；main spec 的 tlm-unit-assembly-cycle-detection requirement 经 ## MODIFIED 合并，新增 PPR-16/17/18） · 原记录：🟡 待批准（2026-12-07 planner 起草 · metis 1 轮覆盖 2 份 · 设计待用户批准 · 载体必须新建，不得挂 json-assembly）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-directional-cycle-detection

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`ADR-X.22`（Proposed）2026-12-07 SU 补 D7 的**方向维度**，`ADR-X.18` / `ADR-X.21` 同日 SU 登记配套口径。

**缺口（D7 的留白，非错误）**：D7 的「图模型口径」写「出向图 = `connections[]` 建成的 `PortPair` 边」——「出向」二字**预设了方向**，而 D7 通篇未定义方向来源。实现侧的三色 DFS（`src/core/module_factory.cc:1944-1995`）**不区分方向**：边方向 = `PortPair` 的 `side_a→side_b`，而 5 个建 pair 点（`:1000/1568/1580/1735/1898`）**一律**把 src / master / initiator 放 `side_a` ⇒ 任何「A 请求给 M + M 响应回 A」的**合法**双向单元对被合成 `A→M→A` 的 2-环 ⇒ **误拒**。

**方向为什么必须显式声明**：合法双向对与真·请求 2-环在装配期可观测的三个维度上**同构**（端口 C++ 类型 / 端口身份 / pair 拓扑）⇒ 「按角色对、按 pair 结构、按端点标签形态推导」三条路**结构性不可行**；方向在装配期**不可知**（由运行时包类型 `PKT_REQ`/`PKT_RESP` 承载）⇒ 方向只能来自**声明**。

**两项配套事实**：

1. `ADR-X.21` D7 已定「端口声明 = 类型级 C++；JSON 只负责暴露与连接」⇒ 方向归 **C++ 端口声明面** ⇒ ⛔ 不新增 JSON 键、⛔ 不改 `connections[]` 形状 ⇒ `ADR-X.21` D1「⛔ 无第二套连接键」**不受影响**；F-10 的「`connections[]` 消费者 ≥6」**不受影响**。
2. 方向属性**仅**作装配期结构标注 ⇒ ⛔ 绝不用于推导 / 覆盖 / 校验 `Packet::type`（`ADR-X.18` D1 的唯一运行时真源）⇒ `ADR-X.18` 已就此追加**窄口径豁免**（选项 C 理由①）。

## 范围

- **In Scope**：方向属性（端口级 C++，仅 `TlmUnitPacketPortInitiator`）· 环检测**按方向子图分别进行** · 环检测判据抽 `public static` 纯函数 · **新增端口级类型判定**（TlmUnit 端点解析为裸 `MasterPort`/`SlavePort` ⇒ 装配期硬错误）· 环检测路径对齐 `classify_endpoint`（消除 `is_tlm_pkt_port`）· delta spec 的 `## MODIFIED`。
- **Out Scope**（⛔ 不得混入本 change）：
  - **跨层环检测**（`ADR-X.22` D7 已显式声明为范围外，含过渡纪律）；
  - **`on_assembled()` 内的代码级转发**（D7 图模型口径排除；⛔ 且 `TlmUnit` 当前**没有**该虚函数 ⇒ 属 `json-assembly` change，未实施）；
  - **运行时 `hop_count` 深度守卫**（`ADR-X.18` E-1 已否决；本次提前重议结论 = **维持否决**）；
  - **JSON 连接字段扩展**（方向已定为端口级属性）；
  - `ADR-X.21` D1~D8 / `ADR-X.22` D1~D8 **正文**（只允许 `## Status Update` 追加）；
  - **精确判环**（见 Why 的显式取舍）。

## Why

**症状（可复现）**：`ModuleFactory` 的装配期三色 DFS 在**不区分方向**的出向图上判环 ⇒ 「A 请求给 M + M 响应回 A」的**合法**双向单元对 = `A→M→A` 的 2-环 ⇒ 硬错误误拒。

**为什么现在重要**：JSON 装配面（`cpptlm-tlm-unit-json-assembly`）落地后，**第一个**合法双向拓扑即被拒 ⇒ 该误拒会直接挡住**用户自写拓扑**的入口 ⇒ 守卫的**可信度**比守卫的**存在**更重要（会误拒的守卫比没有守卫更糟）。

**显式取舍（健全但不精确）**：本 change 的义务口径 = **健全但不精确** ⇒ 「运行时被应答单元截断的环」（`A→B→C→D→A`，A 为应答方 ⇒ 运行时不转发 ⇒ 无 livelock）**仍被拒** ⇒ 这是**显式接受**的残余误拒（`ADR-X.22` SU）⇒ ⛔ **不得**按「精确判环」审本 change 的 AC ⇒ 该残余误拒写成**一条可断言的期望**（AC-13）。

**交付物**：不是「把 2-环误判改掉」，而是「方向 = 显式声明 + 按方向子图分别判环」这套**可扩展机制**（下一棒 `json-assembly` 依赖它）。

## What Changes

1. **方向属性（端口级 C++）**：
   - **落点**：**仅** `TlmUnitPacketPortInitiator`（⛔ 不扩到 `SimplePort`/`MasterPort`/`SlavePort`；⚠️ `TlmUnitPacketPortTarget` **不携带方向参数** ⇒ 不存在「两端声明不一致」态）。
   - **语义**：声明「**本端口发起的**流量是请求还是响应」= 该 pair **承载**的方向；⚠️ 物理 pair **仍双向可流**（`SimplePort::send → 对端 recv`，`include/core/simple_port.hh:57-63`）⇒ 属性**只**决定该 pair 的边**进入哪个方向子图**，⛔ 不意味着「该端口只收或只发」。
   - ⚠️ **去掉「其唯一 `PortPair`」这一依赖**：该前提**仅在 Step 7c 的 TlmUnit pkt 分支成立**（`src/core/module_factory.cc:1728-1733` 的 `isBound()` 守卫）；**Step 6 的 L1 路径**（`:904`/`:961` → `:993-1004`）**无**该守卫，而本 change 的正例正走该路径 ⇒ 属性必须是**端口级**、不得依赖 pair 唯一性（`ADR-X.22` SU 的该措辞待 architect 同步修正）。
   - **缺失行为（两层并存）**：构造参数**无默认值** ⇒ **漏标 = 编译错**；另保留运行期兜底：属性以 `optional` 承载、为空 ⇒ 装配期**硬错误**（⛔ 不得静默把边丢出两个子图 ⇒ 静默漏检）。
   - **命名**：避开裸 `direction`（与 `ADR-X.18` 的运行期「方向」同名异义 ⇒ 易被误用）⇒ 建议 `initiates`（**最终命名由 builder 决定**）。
   - **构造点 blast radius（7 处必改）**：`include/poc/poc_unit.hh:192/194`（PoC 独立 target）+ `test/test_tlm_unit_packet_plane.cc:48/189/237/594/634` ⇒ 「落点仅 Initiator ⇒ blast radius 不扩到全部端口」**只对端口类型成立、对构造点不成立**。PoC 的 `ext_req_out_` / `ext_resp_out_` 天然对应两种方向。
2. **两张独立维度表（⛔ 不得合成一个 enum）**：
   - **方向维度** = {Request, Response}（**2 种**，无第四种）；
   - **平面维度** = {两端皆 `TlmUnitPacketPort*` / 一端 `TlmUnitPacketPort*` 一端非}（**2 种**）⇒ 新 spec 的「边两端必为 `TlmUnitPacketPort*` ⇒ 硬错误」属**平面维度**，与方向子图分解**正交**。
3. **边分类规则**：一条 pair 的方向 = 其 **initiator/master 侧**端口（= `PortPair` 构造第一参 = `side_a`）的方向属性；该 pair **只**进入**这一个**方向子图 ⇒ 每 pair 在每子图**至多一条边** ⇒ 判环在子图上进行。⚠️ `side_a` 恒为 master 这条依赖 `getDownstreamPort` 的**静态类型**（`:1702`）⇒ 实施者若改用 `dynamic_cast<SimplePort*>` 泛化即破。
4. **新增端口级类型判定（落点必须精确）**：`classify_endpoint`（`:614-670`）是**模块级**分类且**已含**类型判定（`:630`），但其 ② 分支（`:635`）命中 TlmUnit 自身 PortManager 标签即 `return 2`、**不做端口级判定** ⇒ 已注册的**裸** `MasterPort` 同样返回 2 而**不抛错**；`is_tlm_pkt_port`（`:673-677`）亦不拒「模块是 TlmUnit 但端口非 `TlmUnitPacketPort*`」⇒ **两个既有机制都不产生该硬错误** ⇒ 必须**新增**：判定插在 ② 分支**之前/之内**，按 getter **静态类型**分别判（`MasterPort*` vs `SlavePort*`）⇒ ⛔ **不在环检测图构造处**（否则「TlmUnit + 裸端口连**非** TlmUnit 模块」结构性漏检）。
5. **环检测路径对齐 spec**：环检测**不再**使用 `is_tlm_pkt_port`；模块级平面归属复用 `classify_endpoint`（spec 原文所指）⇒ ⛔ 不得声称「复用 `classify_endpoint`」即已获得端口级判定（那是**新增**能力）。
6. **判据抽 `public static` 纯函数**（边表 → `optional<string>` 环路径），用**合成边表**直接测正/反例 ⇒ 不依赖「生产 `TlmUnit` 经工厂装配」这一当前不存在的前置（先例 `include/core/module_factory.hh:344-351`）。
7. **delta spec（binding 面）**：`<change>/specs/tlm-unit-packet-plane/spec.md` 含 `## MODIFIED` —— ① `PPR-13` 的 WHEN 由「`connections[]` 形成 `A → B → A`」收窄为「**同方向** `A → B → A`」；② 新增正例场景「**合法双向单元对 ⇒ 装配成功**」；③ requirement 正文加「边两端必为 `TlmUnitPacketPort*`（方向属性载体）⇒ 否则装配期**硬错误**」；④ requirement 正文**分两句**写：「模块级平面归属**复用** `classify_endpoint`」+「端口级类型判定为**新增**能力」。
8. **盲区显式登记（⛔ 不得留白）**：① **同层代码级转发**成环不在图内（代码级转发不建 `PortPair`）⇒ 不检出；② **`getOwner()==nullptr`** 的 pair 被 `:1950` 的 `if (!from || !to) continue;` **静默丢弃** ⇒ 其方向属性**从不被校验** ⇒ 「缺失即 fail-loud」在该路径**不可达** ⇒ 登记为盲区（⛔ 不要求 owner 非 null：既有测试 `test/test_tlm_unit_packet_plane.cc:189` 传 null ⇒ 改它会扩大范围）。

## Acceptance

- [ ] **AC-1（⭐ 决定性）**：合成边表 = **两个互不相交的方向子图、每个各含一个 2-环** ⇒ 必须**分别**报出**两个**环路径 ⇒ 若实现仍合并判环 ⇒ 必红（**唯一**能证「按方向子图分别判环」的 fixture）。
- [ ] **AC-2（⭐ 决定性）**：同一对端口，把两个 initiator 的**方向属性对调** ⇒ 合成 2-环 ⇒ 必红 ⇒ 区分「分解生效」与「根本没判环」。
- [ ] **AC-3（⭐ 决定性，装配层正例）**：走**工厂路径** —— 测试侧 `TlmUnit` 派生类（先例 `test/test_tlm_unit_packet_plane.cc:45-65` 的 `TlmUnitProbe` + `:88` `registerModule<TlmUnitProbe>` + `:133-142` 的 `run_factory()` / `capture_stderr()`）挂**两个 initiator**（`req_out`=Request、`resp_out`=Response）+ 各自 target；JSON `connections` = `A.req_out→M.req_in` 与 `M.resp_out→A.resp_in` ⇒ `instantiateAll` 返回 **true** + stderr 无「环」字样 ⇒ ⛔ **不得**用 PoC 手工拓扑（不经 `instantiateAll` ⇒ 无判别力）⇒ **不需要**新增生产 `TlmUnit` 类型、**不需要**动 `include/poc/`。
- [ ] **AC-4（⭐ 决定性，装配层反例）**：同一拓扑但**两对都标 Request** ⇒ `instantiateAll` 返回 **false** + stderr 含环路径节点序列（`A -> M -> A` 形态）。
- [ ] **AC-5（纯函数契约）**：判据为 `public static` 纯函数（边表 → `optional<string>`）⇒ 同输入两次调用结果**相同** + 边表**不被修改**（`const` 入参）。
- [ ] **AC-6（⭐ 决定性，编译期不可省）**：`std::is_constructible_v<TlmUnitPacketPortInitiator, 含方向参数>` 为真 ∧ **不含方向参数**的构造为**假** ⇒ 漏标 ⇒ 编译红（⛔ 若方向参数带默认值 ⇒ fail-loud 永不可达 ⇒ 本 AC 是它的护栏）。
- [ ] **AC-7（运行期兜底）**：方向属性若为 `optional` 且为空 ⇒ 装配期**硬错误**（与 AC-6 并存）。
- [ ] **AC-8（⭐ 决定性，落点判别力）**：一个 `TlmUnit` 派生类用 `mirrorExistingDownstreamPort` 注册**裸 `MasterPort`** ⇒ 连接它 ⇒ 装配期**硬错误** ⇒ ⛔ 若只在环检测图构造处判，则「TlmUnit + 裸端口连**非** TlmUnit 模块」**不报错**（另一端非 TlmUnit ⇒ 不进图）⇒ 必红（**唯一**能证「落点 = 端点分类阶段」的 fixture）。
- [ ] **AC-9（漂移已修）**：环检测路径**不再**使用 `is_tlm_pkt_port`（`src/core/module_factory.cc:673-677`）⇒ 或以 AC-8 的硬错误作可观测后果。
- [ ] **AC-10（既有拓扑零新增报错）**：`[tlm_unit]` 全组 rc=0 **且 stderr 与基线逐字相同**（⛔ 不是「无新增报错」）+ `ADR-X.23` V23-5 的 5 份具名配置 rc=0 ⇒ 覆盖「新「边两端必为 Packet 端口」条款把「一端 Packet 一端非」变成硬错误」的**行为变更**。
- [ ] **AC-11（契约落地）**：`<change>/specs/tlm-unit-packet-plane/spec.md` 存在 + 含 `## MODIFIED` + `tlm-unit-assembly-cycle-detection` requirement + `PPR-13` 的 WHEN 收窄为「**同方向** `A→B→A`」+ **新增正例场景**「合法双向单元对 ⇒ 装配成功」+ requirement 正文含「边两端必为 `TlmUnitPacketPort*` ⇒ 否则硬错误」+「模块级平面归属复用 `classify_endpoint`」+「端口级类型判定为**新增**能力」；且 `openspec validate <change> --strict` 通过。
- [ ] **AC-12（覆盖矩阵）**：合成边表覆盖 **空图 / 单点 / 自环 / 2-环 / 3-环 / 多连通分量 / 同一节点跨两个方向子图 / 两子图各含一环**（= AC-1）⇒ 另须覆盖「**自环**（`u.p_out→u.p_in`）在两个方向子图上都是自环 ⇒ 仍被拒」。
- [ ] **AC-13（口径固化）**：构造「运行时被应答单元截断的环」（`A→B→C→D→A`，A 为应答方）⇒ **仍被拒**且 stderr 含环路径 ⇒ 把「健全但不精确」从隐藏缺陷变成**显式期望**（⛔ 不得按「精确判环」审本 AC）。
- [ ] **AC-14（盲区登记）**：文档 / AC 中明写**三**条盲区 —— ① 同层**代码级**转发成环不在图内 ⇒ **不检出**（已接受范围外）；② `getOwner()==nullptr` 的 pair 被静默丢弃 ⇒ 其方向属性从不被校验（`src/core/module_factory.cc:1950`）；③ **同一端口被两个 pair 绑定**时（Step 6 通用路径无 `isBound()` 守卫，`ADR-X.23` F-19 / `ADR-X.22` B-9）⇒ 该端口的**单个**方向属性被多条边共享、无法表达「不同 pair 承载不同方向」；且被覆盖的第一条 pair 是**单向半孤儿**（`src` 侧被改路、`dst1.send()` 仍落 src）⇒ 其方向语义**不可信**、处置**未定义**。⚠️ **L1 直连也走 Step 6**（`test/test_tlm_unit_packet_plane.cc:531-541` 明写「Step 6 解析」）⇒ `src/core/module_factory.cc:1729-1733` 的 Packet 守卫对 L1 **不可达**，⛔ 不能作为「本 change 覆盖」的依据 ⇒ 非 `TlmUnitPacketPort` 专属路径的多 pair 情形**显式登记为未定义**、⛔ 不得静默按某一条处理；三者**显式登记**、⛔ 不得留白。
- [ ] **AC-15（负向机检）**：方向属性的取值点**不得**依赖 `getName()` 后缀（`req_*`/`resp_*` 四后缀）或 `dynamic_cast<MasterPort*>` 角色 ⇒ 负向机检可 grep（`ADR-X.18` 选项 C 已否决命名承载）。

## Capabilities

**新获得**：

- 装配期结构守卫**不误拒**合法双向拓扑（下一棒 `json-assembly` 可承接用户自写 JSON 的前置条件）。
- 方向成为**显式、类型级、可 fail-loud** 的声明（编译期 + 运行期两层）。
- 环检测判据成为**可独立单测**的 `public static` 纯函数（合成边表直测）。
- spec 与实现重新对齐（`is_tlm_pkt_port` ↔ `classify_endpoint` 漂移消除）。
- 裸端口 TlmUnit 端点成为**装配期硬错误**（不再静默进入装配）。
- 方向 × 平面两张维度表分离 ⇒ 后续可扩展（新增方向类型不影响平面判定）。

**明确不获得**（⛔ 不在本 change）：

- **不**实现跨层环检测；**不**含 `on_assembled()` 内的代码级转发。
- **不**新增 JSON 连接字段；**不**改 `ADR-X.21` D1~D8 / `ADR-X.22` D1~D8 正文。
- **不**做精确判环（残余误拒已显式接受，AC-13）。
- **不**提供「生产 `TlmUnit` 派生类 + 示例 JSON」这类可用物（属 `json-assembly` change 的 AC-14）。

## Impact

**受影响面（实测口径）**：`src/core/module_factory.cc`（方向判定 + 公开 static 环检测 + 端口级类型判定 + `classify_endpoint` 对齐）· `include/core/tlm_unit_packet_port.hh`（方向属性）· `include/poc/poc_unit.hh`（**2 处**构造）· `test/test_tlm_unit_packet_plane.cc`（**5 处**构造 + 新用例）· `openspec/changes/<c2>/specs/tlm-unit-packet-plane/spec.md`（delta）· `docs/adr/ADR-X.22-*.md`（立项后回填 AC 编号，⛔ 只追加 `## Status Update`）。

**回滚**：与 `cpptlm-port-manager-ownership-lifetime` **文件面几乎不交**（`port_manager.hh` vs 上述）⇒ 可独立 revert；revert 后 ⇒ 合法双向拓扑重新被误拒 ⇒ **不影响** CI 绿门（后者独立成立）。

**跨 change 断言**：`cpptlm-port-manager-ownership-lifetime` 落地后端口释放时机提前 ⇒ 本 change 的方向属性**读取点全在装配期**（构造期 / 配置期）⇒ 不受端口释放时机影响 ⇒ 两份 AC 合并执行仍绿。

**跨角色待办（architect 面，本 change 不代办）**：

1. ~~`ADR-X.22` 2026-12-07 SU 的方向属性语义措辞修正~~ ✅ **已完成（2026-12-07）**：architect 已追加 A4 SU（oracle **APPROVE**），语义改为「**本端口发起的**流量是请求还是响应」，补全守卫引用（Packet `:1729-1733` / exposed `:1875-1876` / Step 6 `:993-1004` 无守卫），并声明跨 ADR 覆盖 `ADR-X.18:230` / `ADR-X.21:185`；本 change 的 AC-14 盲区③已同批对齐。
2. ~~`ADR-X.22` / `ADR-X.21` 元数据的 `关联 change` 指针改名~~ ✅ **已处置 —— 不需要改元数据**：ADR-X.22 元数据 `backlog: cpptlm-tlm-unit-json-assembly` 与 ADR-X.21 元数据 `backlog: cpptlm-tlm-unit-subtopology` **均指向存在的 improvement**，不应改；C2 的载体名已由 architect 在 ADR-X.22 SU **追加最终裁定**（2026-12-07）定为 `cpptlm-tlm-unit-directional-cycle-detection`。

**风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 判据被写成「精确判环」⇒ 残余误拒被当失败 | AC-13（残余误拒 = 显式期望）+ Why 段取舍 |
| R2 | 正例用 PoC 手工拓扑 ⇒ 平凡满足 | AC-3 明令走工厂路径（`TlmUnitProbe` 先例） |
| R3 | 裸端口硬错误落在图构造处 ⇒ 漏检 | AC-8（⭐ 落点判别力） |
| R4 | 方向属性带默认值 ⇒ fail-loud 永不可达 | AC-6（编译期）+ AC-7（运行期兜底） |
| R5 | 新「边两端必为 Packet 端口」条款把「一端 Packet 一端非」变成硬错误 ⇒ 既有拓扑新增报错 | AC-10（stderr 逐字相同） |
| R6 | 属性名用 `direction` ⇒ 与 `ADR-X.18` 运行期方向同名异义 ⇒ 被误用 | What Changes §1（建议 `initiates`）+ AC-15（负向机检） |
| R7 | 边分类改用 `dynamic_cast<SimplePort*>` ⇒ `side_a` 恒为 master 的前提破 | What Changes §3（⚠️ 静态类型依赖明示） |

## metis 结论

> metis 1 轮（2026-12-07）· 覆盖清单：`cpptlm-port-manager-ownership-lifetime` + `cpptlm-tlm-unit-directional-cycle-detection`（同一轮，逐份处置）。本节只记**本文件**的处置。

| # | Finding | 处置 |
|:--:|---|---|
| N1 | **隐藏意图被误读为「修一个误拒 bug」** ⇒ 交付物应是可扩展机制 | **采纳**：Why 段写「交付物 = 方向显式声明 + 方向子图分别判环这套**可扩展机制**」+ 「守卫可信度 > 守卫存在」 |
| N2 | **方向维度与平面维度被混用** ⇒ 「边两端必为 Packet 端口」会把「一端 Packet 一端非」变成硬错误 | **采纳**：What Changes §2 拆成两张独立维度表 + Capabilities 列「方向 × 平面分离」；AC-10 覆盖该行为变更 |
| N3 | **「其唯一 `PortPair`」是错误前提** —— 该前提仅 Step 7c 成立，正例走的 Step 6 L1 路径无 `isBound()` 守卫 | **采纳**（**修改在 architect 面**）：本 change 的 What Changes §1 已按「本端口发起的流量」表述 + 显式写明前提失效路径；`ADR-X.22` SU 的同步修正登记为 Impact「跨角色待办」1 |
| N4 | **属性名 `direction` 与 `ADR-X.18` 运行期方向同名异义** ⇒ 易被误用 | **采纳**：What Changes §1 建议 `initiates`（最终命名由 builder 决定）+ AC-15 负向机检 |
| N5 | **同层代码级转发的环未登记为范围外** ⇒ verifier 会问「为何没检出」 | **采纳**：范围段 + AC-14 盲区登记① |
| N6 | **`TlmUnit` 没有 `on_assembled()`** ⇒ AC 不得依赖尚未存在的机制 | **采纳**：范围段明示 + What Changes §6（判据只针对**当前已存在**的 pair） |
| N7 | **「合法双向对能装配」用 PoC 手工拓扑 ⇒ 平凡满足** | **采纳**：AC-3 明令走工厂路径 + 给出 `TlmUnitProbe` / `registerModule` / `run_factory()` / `capture_stderr()` 现成先例 ⇒ **不需**新生产类型 |
| N8 | **只测纯函数 ⇒ 不证装配期真的调了它** | **采纳**：AC-1/AC-2（纯函数层）+ AC-3/AC-4（装配层）**两条并列** |
| N9 | **「方向缺失即 fail-loud」若参数带默认值 ⇒ 永不可达** | **采纳**：AC-6（编译期不可省）+ AC-7（运行期兜底）两层并存 |
| N10 | **「边两端必为 Packet 端口」只测拒绝 ⇒ 全拒也过** | **采纳**：AC-3（合法 Packet 连接必须成功）+ AC-10（既有组 stderr 逐字相同） |
| N11 | **只测 2-环 ⇒ 可能只是「把环判关掉」** | **采纳**：AC-12（8 类覆盖矩阵）+ AC-1（两子图各一环 = 唯一决定性 fixture）+ AC-2（方向对调） |
| N12 | **无对称反向 fixture ⇒ 区分不了「分解生效」与「根本没判环」** | **采纳**：AC-2（⭐ 方向属性对调 ⇒ 必红） |
| N13 | **「判定复用 `classify_endpoint`」写成 grep ⇒ 平凡满足** | **采纳**：AC-9（不再使用 `is_tlm_pkt_port`）+ AC-8（以硬错误作可观测后果） |
| N14 | **只改实现、不落 delta spec ⇒ 契约与实现长期互相矛盾** | **采纳**：AC-11（delta spec 存在 + 5 项改写逐条 + `openspec validate --strict` 通过） |
| N15 | **spec 原文照抄会让实施者以为端口级判定已具备** | **采纳**：What Changes §5 + AC-11（requirement **分两句**写） |
| N16 | **`getOwner()==nullptr` 的 pair 被静默丢弃 ⇒ 「缺失即 fail-loud」在该路径不可达** | **采纳**：AC-14 盲区登记②（⛔ 不要求 owner 非 null：既有测试 `test/test_tlm_unit_packet_plane.cc:189` 传 null ⇒ 改它会扩大范围） |
| N17 | **change 名 `cycle-direction` 易读成「环的方向」** | **采纳**（user 裁决 2026-12-07：**改名**）：本文件名为 `cpptlm-tlm-unit-directional-cycle-detection`；`ADR-X.22`/`ADR-X.21` 指针同步修正登记为待办 2 |
| N18 | **C2 的判据只存在于 SU 的一段散文 ⇒ 契约强度天然弱一档** | **采纳**：本 change **自行展开** V22-19b 为 AC-1~AC-15 的完整清单（⛔ 不以「引用 V22-19b」代替展开） |
| N19 | **C1/C2 的方向属性寿命受 C1 的端口寿命契约管辖** | **采纳**：Impact 的「跨 change 断言」明写「方向属性读取点全在装配期 ⇒ 不受端口释放时机影响 ⇒ 两份 AC 合并执行仍绿」 |
