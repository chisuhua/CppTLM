# cpptlm-tlm-unit-directional-cycle-detection

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-directional-cycle-detection
**siblings**: []

## Why

**症状（可复现）**：`ModuleFactory` 的装配期三色 DFS 在**不区分方向**的出向图上判环 ⇒ 「A 请求给 M + M 响应回 A」的**合法**双向单元对 = `A→M→A` 的 2-环 ⇒ 硬错误误拒。

**为什么现在重要**：JSON 装配面（`cpptlm-tlm-unit-json-assembly`）落地后，**第一个**合法双向拓扑即被拒 ⇒ 该误拒会直接挡住**用户自写拓扑**的入口 ⇒ 守卫的**可信度**比守卫的**存在**更重要（会误拒的守卫比没有守卫更糟）。

**显式取舍（健全但不精确）**：本 change 的义务口径 = **健全但不精确** ⇒ 「运行时被应答单元截断的环」（`A→B→C→D→A`，A 为应答方 ⇒ 运行时不转发 ⇒ 无 livelock）**仍被拒** ⇒ 这是**显式接受**的残余误拒（`ADR-X.22` SU）⇒ ⛔ **不得**按「精确判环」审本 change 的 AC ⇒ 该残余误拒写成**一条可断言的期望**（AC-13）。

**交付物**：不是「把 2-环误判改掉」，而是「方向 = 显式声明 + 按方向子图分别判环」这套**可扩展机制**（下一棒 `json-assembly` 依赖它）。

`ADR-X.22`（Proposed）2026-12-07 SU 补 D7 的**方向维度**，`ADR-X.18` / `ADR-X.21` 同日 SU 登记配套口径。

**缺口（D7 的留白，非错误）**：D7 的「图模型口径」写「出向图 = `connections[]` 建成的 `PortPair` 边」——「出向」二字**预设了方向**，而 D7 通篇未定义方向来源。实现侧的三色 DFS（`src/core/module_factory.cc:1944-1995`）**不区分方向**：边方向 = `PortPair` 的 `side_a→side_b`，而 5 个建 pair 点（`:1000/1568/1580/1735/1898`）**一律**把 src / master / initiator 放 `side_a` ⇒ 任何「A 请求给 M + M 响应回 A」的**合法**双向单元对被合成 `A→M→A` 的 2-环 ⇒ **误拒**。

**方向为什么必须显式声明**：合法双向对与真·请求 2-环在装配期可观测的三个维度上**同构**（端口 C++ 类型 / 端口身份 / pair 拓扑）⇒ 「按角色对、按 pair 结构、按端点标签形态推导」三条路**结构性不可行**；方向在装配期**不可知**（由运行时包类型 `PKT_REQ`/`PKT_RESP` 承载）⇒ 方向只能来自**声明**。

**两项配套事实**：

1. `ADR-X.21` D7 已定「端口声明 = 类型级 C++；JSON 只负责暴露与连接」⇒ 方向归 **C++ 端口声明面** ⇒ ⛔ 不新增 JSON 键、⛔ 不改 `connections[]` 形状 ⇒ `ADR-X.21` D1「⛔ 无第二套连接键」**不受影响**；F-10 的「`connections[]` 消费者 ≥6」**不受影响**。
2. 方向属性**仅**作装配期结构标注 ⇒ ⛔ 绝不用于推导 / 覆盖 / 校验 `Packet::type`（`ADR-X.18` D1 的唯一运行时真源）⇒ `ADR-X.18` 已就此追加**窄口径豁免**（选项 C 理由①）。

## What Changes

**In Scope**:

- **In Scope**：方向属性（端口级 C++，仅 `TlmUnitPacketPortInitiator`）· 环检测**按方向子图分别进行** · 环检测判据抽 `public static` 纯函数 · **新增端口级类型判定**（TlmUnit 端点解析为裸 `MasterPort`/`SlavePort` ⇒ 装配期硬错误）· 环检测路径对齐 `classify_endpoint`（消除 `is_tlm_pkt_port`）· delta spec 的 `## MODIFIED`。
- **Out Scope**（⛔ 不得混入本 change）：
  - **跨层环检测**（`ADR-X.22` D7 已显式声明为范围外，含过渡纪律）；
  - **`on_assembled()` 内的代码级转发**（D7 图模型口径排除；⛔ 且 `TlmUnit` 当前**没有**该虚函数 ⇒ 属 `json-assembly` change，未实施）；
  - **运行时 `hop_count` 深度守卫**（`ADR-X.18` E-1 已否决；本次提前重议结论 = **维持否决**）；
  - **JSON 连接字段扩展**（方向已定为端口级属性）；
  - `ADR-X.21` D1~D8 / `ADR-X.22` D1~D8 **正文**（只允许 `## Status Update` 追加）；
  - **精确判环**（见 Why 的显式取舍）。

**Out of Scope**:

- (no items specified)

## Capabilities

- 装配期结构守卫**不误拒**合法双向拓扑（下一棒 `json-assembly` 可承接用户自写 JSON 的前置条件）。
- 方向成为**显式、类型级、可 fail-loud** 的声明（编译期 + 运行期两层）。
- 环检测判据成为**可独立单测**的 `public static` 纯函数（合成边表直测）。
- spec 与实现重新对齐（`is_tlm_pkt_port` ↔ `classify_endpoint` 漂移消除）。
- 裸端口 TlmUnit 端点成为**装配期硬错误**（不再静默进入装配）。
- 方向 × 平面两张维度表分离 ⇒ 后续可扩展（新增方向类型不影响平面判定）。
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

