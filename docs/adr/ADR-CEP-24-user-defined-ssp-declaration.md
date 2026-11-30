# ADR-CEP-24: 用户自定义稳定态协议（SSP）声明面与自定义接入路径

> **状态**: 🟢 **Proposed** ✅ **已签发**（v1.0 · 2026-11-26 —— **metis 1 轮已处置** + **oracle 1 轮 `APPROVE`**（3 项 must-fix 全落）+ **critic 1 轮 `APPROVE_WITH_CONDITIONS`**（`mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER** · 2 SHOULD_FIX + 4 NIT 全处置）双审闭合；⛔ **签发 ≠ 可实施** —— 决策 3 两维度未定义 ⇒ S1 待 §8 F5 补齐；详见文末 **Status Update**）
> **日期**: 2026-11-26 · **作者**: CppTLM build agent（architect mode）
> **作用域**: 「**用户自定义稳定态协议（SSP）**」的 ①**表达面**（数据声明 + 通用解释器）· ②**能力边界** · ③**归口** · ④**手写接入路径**
> ⛔ **本 ADR 不含**: 「从 SSP **生成**瞬态态 + 在飞事务」⇒ **ADR-CEP-26**（另立 + `ADR-CEP-18` 追加 SU 声明取代范围）；「协议语义层 hop / 时序 + 引擎 egress 接 fabric」⇒ **ADR-CEP-25**（另立）
> **父决策**: **无**（新决策；⛔ 不取代任何既有 ADR）
> **关联真源**: `docs/architecture/07-coherence-exploration-platform.md` §5 · `ADR-CEP-00` 决策 1 / 4 + SU 2026-11-11 / 12 · `-02`（10 流 + perm 锁）· `-05`（`INV-CEP-05-IC1`）· `-07` 决策 3 · `-09`（`INV-CEP-09-IC1`）· `-12` · `-13` 决策 5/6 · `-17` 决策 3/5/6 · `-18` 决策 1/4/5/6 · `-20` 决策 5/6 · `-23` 决策 2
> **一手锚点**（实测，逐 `file:line` 核实）：
> - **SSP 表达面已在仓内，但逐协议手写**：`include/tlm/cep/mesif_state_spec.hh:80-145`（`kStateCount=5` / `kEventCount=6` / `kPermCount=4` · `transition[][]`（`0xFF` = 空洞）· 逐格 `Basis{kind,origin_kind,pending,ref,note}` · 5→4 `perm` 投影 + 逐格依据 · `Deviation` 偏离清单 · `:142-143`「**数据只存在这一处** ⇒ 无双份数据」）；同型 **6** 份：`mesif_state_spec.hh`(937 行) · `tilelink_state_spec.hh`(945 行 · 3 态/4 事件) · `cxl_state_spec.hh`(682 行 · 4 态) · `cxl_dcoh_state_spec.hh`(516 行) · `nvlink_sharp_state_spec.hh`(673 行) · `ualink_inc_state_spec.hh`(822 行)
> - ⭐ **事件词表是「逐协议」的，仓内无跨协议 canonical 事件词表**：`cxl_state_spec.hh:69`（事件词表段）· `mesif_protocol_engine.hh:189`（「规约的 **6 事件词表**(Rd/RdUnique/Wr/Upgrade/SnpShared/SnpUnique)没有『降级为 S』的…」）⇒ **`ADR-CEP-02` 的 canonical 10 流是「流」不是「事件」**（`flow_support` = 10 流覆盖矩阵，⛔ 非引擎事件字母表）
> - ⭐ **`source_registry.hh` 三档 `RefKind` 对「用户自定义」无对应档**：`:28-32`（`SpecClause` / `PublicNonnormative` / `RepoDerived`）+ `:97-100`（未登记 id ⇒ `registered=false` ⇒ **fail-closed**）⇒ 用户自创协议**无来源可引**；**实例声明面**：`protocol_instance.schema.json` —— `properties` **14** = **13 必含**（`required`）+ **1 可选**（`combination_contract`），⚠️ `test/test_cep_schema.cc:443`（`REQUIRE(props.size() == 14)`）+ `:480`（**机器锁定** `ADR-CEP-12` 含「13 个顶层属性」）⇒ **「13」是 `required` 口径**；`family` 枚举 = `protocol_family.hh:43-47` 的 **3** 值
> - **「新声明面不进 schema」先例**：`engine_capabilities.hh` + `hop_timing_capabilities.hh` —— 均为 C++ constexpr 声明表 + 独立判据 + 反向存在性闸，⛔ 均未扩实例面 13 键
> - **归口**：`ADR-CEP-00:70-94`（决策 4 gem5 Ruby 豁免）· `:32-40`（决策 1 代码归口 + 设计权威分层）· ⭐ `ADR-CEP-20:88`（「仅当需要**新协议语义的设计**(而非实现既有设计)时,才按 `ADR-CEP-00` 的单向门取 ArchForge 的设计权威」）· **反向先例三条**：Entry #543 归档裁决「协议 FSM 语义设计归 ArchForge」· gap 台账 G3 协议侧归 ArchForge · `ADR-CEP-20` 决策 5 单向门
> - **缺口台账**：`.rddf/roadmap/cep-gen-family-gap-closure.md` §2.2 F1~F8（**瞬态态合计 = 1** · 6/8 零发射 · 3/8 无引擎）· §2.3 G1~G10 · §5.1 T1~T4 复评（结论「全未达」）
> - **约束源**：`ADR-CEP-02:62`（`CEN-Ib11` `perm` **4 值锁**）· `ADR-CEP-05:164`（`INV-CEP-05-IC1` Stub **只暴露稳定态**）· `ADR-CEP-09:125`（`INV-CEP-09-IC1` 装配期无环为**必过项**）· `ADR-CEP-17:112-118`（决策 5 **HTM 排除**）· `:99`（决策 3 token / HTM 私有状态归插件）· `ADR-CEP-18:86-101`（决策 4 演进位「SSP 描述 → 插件生成」+ *Gen 族层 ↔ CEP 对应物*：SSC → `ADR-CEP-14` ✅ · **MSD 消息停滞检测 → 暂无对应**（唯一缺件）· 最小化 → `ADR-CEP-12` ✅）· `:103-114`（决策 5 T1~T4）· `ADR-CEP-23:43`（决策 2 不承载 belief 模型）· `:117-131`（Verification 章形态 + 「归因 id 零新造」先例）
> - **治理面**：`ADR-CEP-00` SU 2026-11-11（Entry #338）「一决策一文档化」残余 + **3 条可判定触发条件** · SU 2026-11-12（Entry #363）**决策块计数口径归一** + R-c/R-d（快照 `test/cep_decision_block_snapshot.json` = **26 份 / 145 块**）· `ADR-CEP-NUMBER-MAP:123-147`（KPI 预算 **10 / 14 / 14**）· `docs/guide/cep-usage.md:144-170`（§12.6 五步授权链）· `include/tlm/cep/AGENTS.md:41/42/45`（铁律 2 / 3 / 6）
> **审稿报告**: `.rddf/reviews/ADR-CEP-24-user-defined-ssp-declaration-review.md`（metis §1 · oracle §2 · critic §3 · 收口清单 §4）—— **metis 1 轮**（✅ 18 条 findings 逐条处置）· **oracle 1 轮**（✅ 判定 `APPROVE`，3 项 must-fix 全落）· **critic 1 轮**（✅ 判定 `APPROVE_WITH_CONDITIONS`，`mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**，2 SHOULD_FIX + 4 NIT 全处置）
> **关联 change**: `backlog: cep-user-defined-ssp-declaration`（**尚未立项** ⇒ AC 编号以 backlog 草稿的 `AC-N` 为准；立项后**回填** change 指针与 AC 映射）

---

## 1. 背景与问题

### 1.1 问题陈述

CEP **不能**让用户自定义一致性协议 —— 不是「没有协议引擎机制」（`ProtocolEngineBase<N>` + `ModuleFactory` 注册机制俱全，`ADR-CEP-07` 决策 3），也不是「没有稳定态协议表达」（仓内有 **6** 份可执行状态机），而是**两者之间没有可承载「用户自己写的协议」的那一层**：

| 现状 | 事实 | 后果 |
|---|---|---|
| 稳定态表达 | 6 份手写 C++ 头，各自定义 `State`/`Event` | 用户要自定义 ⇒ 必须写 C++ ⇒ 门槛 = 编译期 |
| **事件词表** | **逐协议**定义（`cxl_state_spec.hh:69` / `mesif_protocol_engine.hh:189`）⇒ 无跨协议 canonical 词表 | 数据面**缺一个确定的消费集合** ⇒ ⛔ 不可实施（决策 3.1）|
| 实例声明面 | 13 必含 + 1 可选（M1 冻结面）· `family` 仅 3 值 | 内嵌 SSP ⇒ 破契约 + 用户协议无处归族 |
| **来源登记** + 协议中立 | `RefKind` 三档 · 未登记 id **fail-closed**；通用层禁协议名（`INV-CEP-07A-IC2`）| 用户自创协议**无来源可引** ⇒ `Basis.ref` 无处登记；SSP 面须落在「数据值」例外内 |

⇒ **问题**：缺一个**数据驱动**的稳定态表达面，使「用户自定义协议」从「写 C++ 插件」降为「填声明 + 写适配器」，且**不新增实例面契约**。

### 1.2 与 `ADR-CEP-18` 的区别（常被混为一谈）+ 三段路线的拆分

决策 1 排除的是**生成器**（DSL / 解析器 / IR / 生成器），**未排除「手写路径的数据化」** ⇒ 本 ADR 描述协议**怎么被描述**，`ADR-CEP-18` 管协议**怎么被生成** ⇒ 本 ADR **不动** `ADR-CEP-18` 决策 1 / 6（逐条对照见决策 1 子项 1.3）。
**依赖链**（依赖单向 + 决策各自独立）：① SSP 声明面（本 ADR）──► ② 生成器（ADR-CEP-26 · 撞 CEP-18）──► ③ 时序 + egress 接 fabric（ADR-CEP-25）
⚠️ **②③ 之间的硬顺序**：瞬态态时长 = 等对端响应 = **链路往返时延 + 对端处理时间** ⇒ ⛔ 不建模时延 ⇒ 瞬态态零时长 ⇒ 在飞事务退化为计数器 ⇒ **③ 的时序语义是 ② 仿真价值成立的前置**（但 ② 的**算法**可先做）⇒ 交付顺序 ≠ 依赖顺序。

### 1.3 与既有裁决 / 缺口台账的对齐（**必读** —— 不写此节即与台账归属列静默打架）

| 既有件 | 关系 | 本 ADR 处置 |
|---|---|---|
| gap **G1**（协议 FSM 承载能力现状面）| ✅ 已闭（`engine_capabilities.hh`）| 不重做；但 S1 产出**可执行语义面**（⛔ 非现状登记表）—— 决策 1.2 |
| gap **G3**（分层协议组合 = 零）| ⛔ 归属列明写「**跨仓 ArchForge**」| **不触及** |
| gap **G5** / **G10** + **Entry #543 归档裁决**（hop/时序 Out-of-Scope）| G5 ⛔ 论文侧亦未解决 ⇒ **抄不到**；G10 ✅ 本仓可做部分已闭 · ⛔ 补模型归 ArchForge；#543 同 | 均**不触及**；ADR-CEP-25 须显式处理 G10 归属与 #543 的冲突 |
| gap **T1~T4 复评**（§5.1，结论「全未达」）| 本 ADR 的正当性**不是**「T1 已触发」| **不引用** T1~T4 作正当性；ADR-CEP-26 须**显式 supersede** 该复评结论 |
| `ADR-CEP-00` SU 2026-11-11「一决策一文档化」残余 + 3 触发条件 | 触发条件针对**既有** ADR 的**拆出**（取代范围单元素 / 台账裁决改单块 / invariant owner 迁移）| 本 ADR 为**新件**且 ⛔ 不拆既有 ADR ⇒ **不触发**；但 ⛔ **不得**写成「1 份装三段的 umbrella」（正是该治理方向要防的形态）|

---

## 2. 决策

### 决策 1 —— 主决策：CEP 引入「用户自定义稳定态协议（SSP）」能力

**裁定**：CEP 引入用户自定义 SSP 能力，形态 = **独立 SSP 声明面（数据）+ 通用解释器**，归 **CppTLM**。
**子项 1.1 · 归口：机制归 CppTLM / 语义内容归 ArchForge**

`ADR-CEP-00` 决策 4 的 gem5 Ruby 豁免支持「**可插拔机制** = 框架能力」；但仓内已有**三条反向先例**划出更细的线 ⇒ 站得住的表述是二段式：

| 归属 | 内容 | 依据 |
|---|---|---|
| ✅ **CppTLM**（本仓可实施）| ① SSP 声明面 + 通用解释器（**机制**）· ② 手写 adapter / engine 的**接入路径**（**实现既有设计**）| `ADR-CEP-00` 决策 4 + `ADR-CEP-20:88` |
| ⛔ **ArchForge**（须先取设计权威）| **某个具体协议的语义内容**（该协议状态 / 事件 / 序语义**本身**的设计）| `ADR-CEP-00` 决策 1 单向门 + `ADR-CEP-20:88` + Entry #543 / G3 先例 |

⚠️ **适用条件**：若诉求实为「把**某个具体协议**建模」⇒ ⛔ **不适用**本决策 ⇒ 走 ArchForge 单向门。
**子项 1.2 · 产出形态 = 可执行语义面（⛔ 非现状登记表）**

⚠️ 仓内已验证的 G1 / G10 范式产出的是**现状登记表**（声明「有没有」）；本 ADR 要的是**可执行语义面**（**执行**该数据面的稳定态语义）⇒ **新物种**，⛔ 不得按声明面的估时 / 风险写。
**子项 1.3 · 实现形态钉死：数据 + 通用解释器（逐条不触及 `ADR-CEP-18` 决策 1 的四件排除物）**

| 排除物 | 本 ADR 的处置（**逐条**）|
|---|---|
| **DSL** | ⛔ **不引入**。SSP 面是 **JSON 数据**，⛔ 不是一门语言；⛔ 无语法定义 / 无类型系统 / 无语言级扩展点 |
| **解析器** | ⛔ **不引入**。消费方是**既有** JSON loader（`instance_assembly_loader.hh` 同型）；⛔ 无词法/语法分析、⛔ **不生成**解析器代码（⛔ 无 ANTLR / 无 .g4 / 无自举前端）|
| **IR** | ⛔ **不引入**。⛔ 无独立中间层：JSON →（既有 loader）→ C++ 值；⛔ **不**定义 SSP 的 AST / IR 类型 |
| **代码生成** | ⛔ **不引入**。产出是**声明面 + 解释器**；⛔ **不**从声明面**生成** adapter / engine 源码（属 ADR-CEP-26）。⚠️ **用 `ADR-CEP-18` 决策 6 的原文词「生成器」**（⛔ 非本稿早前转述的「代码生成」—— 那更窄，恰好给「烘焙」留辩称空间）|
| **烘焙 / 常量表编译**（**第三条路径 · 本轮新增排除**）| ⛔ **不引入**。「SSP JSON → `*_state_spec.hh` 式 **constexpr 常量表**」的脚本**不生成 adapter / engine 源码** ⇒ 字面上不撞上表四件，**但实质是把「解释器」架空为「生成器 + 数据编译」** ⇒ 撞 `ADR-CEP-18` 决策 1 / 6 的**实质**且**不触发重新评审**。⚠️ **仓内诱惑极强**（`mesif_state_spec.hh` 的 `kTable` 恰是 constexpr 表形态，实施者极可能「生成同款表以复用既有载体与测试面」）⇒ **本 ADR 连「把声明面编译为任何代码产物」的变体一并排除**（产物**不是** adapter / engine 源码也禁止）。守护载体 = V-24-5 的字面清单 |

⇒ **与四件排除物 + 烘焙路径零交集** ⇒ 本 ADR **不需要** `ADR-CEP-18` amendment。

⚠️ **判别力上限的显式继承**（oracle 指出本文未声明）：上表五条排除**全部是「否定存在性」命题** ⇒ 机器闸只能扫关键词 ⇒ 判别力上限 = **措辞 + 评审**。这与既有 `ADR-CEP-18` 的 `V-18-1`（**文档层判据**，其 §4 已明写「机器载体不存在 ⇒ 人工评审 + 台账裁决」）**同源** ⇒ ⛔ **不是新债**，但本文**显式继承**该性质（不做「已机器化」的误称）。

### 决策 2 —— SSP 声明面 = **独立面**（数据驱动）；⛔ 不扩实例面

**裁定**：新增**独立的** SSP 声明面（JSON + **同名** `.schema.json`，per `AGENTS.md:42` 铁律 3），⛔ **不进** `protocol_instance.schema.json`（13 必含 + 1 可选，M1 冻结面）· ⛔ **不扩** `perm` 值域 · ⛔ **不新增** canonical 流 · ⛔ **不新增** `family` 枚举值（决策 3.2）。

**字段组**（⛔ 具体字段名待实施阶段定稿）：**身份**（`id` **全局唯一** + 指向 adapter / engine 的绑定，per `ADR-CEP-12` 的 `adapter` 口径）· **状态集**（稳定态枚举，⛔ 不写协议名）· **事件集**（⛔ 来源见决策 3.1）· **转移表**（`transition[state][event]`，`0xFF` = 空洞 + **逐格 `basis`**，per `mesif_state_spec.hh` 的 `Basis` 五元组）· **perm 投影**（**4 值锁**）· **排序假设**（逐 network × vc，per `ADR-CEP-12`）。
**子项 2.1 · 铁律 2 的落点：SSP 数据文件 = 协议名的**第四类允许面**

`AGENTS.md:41` 铁律 2 规定通用层禁协议名、协议差异只允许出现在 `*_adapter.hh` / `*_state_spec.hh` / `*_protocol_engine.hh` **三类**文件。⚠️ **SSP 数据文件必然携带协议名**（每协议一份声明，其 `id` 即协议标识）⇒ 构成**第四类**允许面。**裁定**：SSP 声明面**数据文件**登记为铁律 2 的第四类允许面（⛔ 扩的是「允许出现协议名」的文件类型清单，⛔ **不是**放宽「通用层禁协议名」）；配套扫描的**允许面须逐字枚举**（⛔ 非开放集，per `ADR-CEP-23` V-23-5 同型纪律）。
**子项 2.2 · 前向兼容：本面同时是「手写解释器」与「（未来）生成器」的**共同输入面**

`ADR-CEP-18` 决策 4 把 SSP 描述面定义为生成器的**输入** ⇒ 本面须预留**机器可序列化**（JSON）· **可逐格 diff**（V-24-2）· **来源可归因**（决策 4 的第 4 档）三项性质 ⇒ 否则 ADR-CEP-26 落地时要么重做、要么产生第二真源。
**子项 2.3 · 校验深度声明：loader 只保「形态 + 引用闭环」，⛔ 不承诺语义**

**裁定**：loader 校验深度 = **形态**（schema / shape / fail-closed）+ **引用闭环**（状态 / 事件 / `Basis.ref` id / perm 值 / flow 引用均在允许集内）；⛔ **不承诺** 活性 / 无死锁 / 一致性 / 兼容性 —— 逐字继承 `ADR-CEP-13` 决策 5 / 6。⚠️ **诚实后果**：一个**有死锁**的 SSP 在 loader 侧**不会被拒绝**（形态合法）⇒ 该缺口**不得**表述为「loader 已把关」⇒ 由实验侧违例闸承担（`ADR-CEP-06`）⇒ V-24-10 以**措辞禁令 + 反向 fixture**钉住。

### 决策 3 —— **两个维度在本 ADR 中冻结为「未定义」**，且**禁止实现阶段自创**

⚠️ 本决策是**「冻结未定义」**（⇒ 实施前置义务），**不是**「留白」。二者若在实施阶段由实现者自决，将分别退化为「自造 mini-DSL」与「改冻结面 schema」。
**子项 3.1 —— 事件字母表的来源（**未定义**）**

**事实**：仓内**无**跨协议 canonical 事件词表（事件集**逐协议**定义）。⚠️ **概念澄清（⛔ 易错点）**：`ADR-CEP-02` 的 canonical **10 流**是「**流**」，`flow_support` 是 10 流覆盖矩阵；⛔ **它不是引擎事件字母表** ⇒ ⛔ **不得**把「事件集 ⊆ 10 流」当作已成立的约束。**裁定**：事件字母表的**来源与扩权方**冻结为未定义 ⇒ 实施前置 = 先补齐来源与扩权规则（新建词表 or 复用既有引擎事件集之一），该补齐**须另行决策**（⛔ 不得由实现阶段自创）。
**子项 3.2 —— 用户可写键子集 + `family` 枚举（**未定义**）**

**事实**：实例面 13 必含键中**哪些用户可写**未裁定；`family` 枚举**仅 3 值** ⇒ 用户协议填哪个？加第 4 值 = **三层同批变更**（oracle NIT③ 核实）—— ① `protocol_instance.schema.json` 的 enum（**M1 冻结面**）② `protocol_family.hh:43-47` 的枚举 + `:53` `kProtocolFamilyCount = 3` + `:113` `static_assert(kProtocolFamilyCount == 3)` ③ `test_cep_protocol_bridge_contracts.cc` 对该枚举的核对 ⇒ **必然触五步链 + 冻结面授权**。**裁定**：冻结为未定义 ⇒ 实施前置 = 逐键裁定 + **显式决策** `family` 是否加值（**代价须与取舍一并亮出**，不得只说「加个枚举值」）。**候选划分（供裁决取用；⛔ 本 ADR 不裁定）**：`transition` + `protocol_version` + `status` 倾向用户可写；`flow_support` / `perm` / `consistency_labels` / `ordering_assumption` / `vc_binding` / `sharer_tracker` / `combination_capabilities` 倾向框架固定（承载跨 ADR 契约面）。**额外未定点**：用户协议的版本语义与 `ADR-CEP-11`（版本锁定表 = 唯一真源）的关系未定义 ⇒ 归入本子项的实施前置。

### 决策 4 —— 来源登记对「用户自定义」的处置：新增 `RefKind::UserDefined`（第 4 档）

**问题**：`RefKind` 三档对用户自创协议**无对应档**（无 `SpecClause`、无 `PublicNonnormative`、也不是 `RepoDerived`）⇒ 未登记 id **fail-closed 判红** ⇒ 任何用户协议的 `Basis.ref` 都无处登记 ⇒ S1 不可用。**裁定**：新增第 4 档 **`UserDefined`**（用户自定义声明 · 无外部来源）：⛔ 不计入 `Direct` · ⛔ 不计入 `B3b`（与 `PublicNonnormative` 同）· **未登记 id 保持 fail-closed** · `Basis.ref` **可空**（无外部来源可引）但其余四字段（`kind`/`origin_kind`/`pending`/`note`）**仍必填** · 须**显式声明**「本声明为用户自定义」（⛔ 不得隐式落 `RepoDerived`）。⚠️ **不改**三档既有语义（⛔ 单向增档 ⇒ 既有 `cep_refkind_coverage` / `cep_basis_source_kind` 判据**不失效**）。

⚠️ **档位语义的精确澄清**（oracle 指出本文未排除的误读）：`UserDefined` 是「**无锚点格**的**兜底档**」，**不是**「用户协议的协议级统一档」。⇒ **逐格 basis 按内容选档**：用户自创协议**不等于**每格都无锚点 —— 用户**可以**基于公开论文设计自有协议，**有外部锚点的格仍应挂既有三档**（`PublicNonnormative` 等）；⛔ **不得协议级统一挂 `UserDefined` 并强制全部格 `ref` 为空**。

⭐ **本决策的诚实性依据（仓内现状佐证）**：`mesif_state_spec.hh:103-108` 的 `resolve_ref` 把**空 `ref` ⇒ 隐式 `resolve("repo")`**（`RepoDerived`）⇒ **仓内现状恰恰是本文选项 G 所否决的伪装**（「无来源」被隐式落成「本仓推导」）。⇒ `UserDefined` 档把这一隐式伪装**显式化** ⇒ **诚实性净改善**（不是新增一层掩盖）。

**两案成本对比（被否方案的代价须留痕）**：**(a) 新增 `UserDefined` 档**（本决策）—— 触碰 `source_registry.hh` 的 `RefKind` 语义（**该头非冻结面** ⇒ 无五步链）· 需同步 `sources.json` + 两 spec + 载体自足白名单 | **(b) 免 `ref` 约定 + 闸白名单** —— 零 schema 变更 · 五步链零次，但把「用户自创」**伪装成**「已签推导」（落 `RepoDerived`）⇒ 违反 fail-closed 的诚实原则，且白名单成为「无来源」的常驻开口。⇒ (a) 成本落在**语义准确**、(b) 成本落在**诚实性** ⇒ **选 (a)**；若实施成本过高可回退 (b)，但须**显式登记**该回退及其诚实性代价（⛔ 不得默默改口径）。

### 决策 5 —— 能力边界（继承式约束，⛔ 不新增契约）

| # | 约束 | 继承自 | 对自定义协议的实际含义 |
|---|---|---|---|
| B1 | canonical **10 流**一次定义（**流**，⛔ 非事件词表）| `ADR-CEP-02`（`CEN-Ib1`）| ⛔ 不得发明新**流**；其**事件**如何映射到流 ⛔ 待决策 3.1 补齐后裁定 |
| B2 | `perm` **4 值锁** | `ADR-CEP-02`（`CEN-Ib11`）| ⛔ 无第 5 个 perm 值（用户可写**子集**）；`atomic` 走 `request` 的**独立属性** |
| B3 | 排序假设**逐网络**声明 | `ADR-CEP-12` | ⛔ 不得用单值表达多网络异序 |
| B4 | **HTM / 事务内存排除** | `ADR-CEP-17` 决策 5 | ⛔ 不得引入 read-set / write-set / 事务中止语义 |
| B5 | **token 权限携带**归插件内部 | `ADR-CEP-17` 决策 3 | ⛔ 声明面**不表达** token（此类协议形态为 `BroadcastNull` 或「不参与」）|
| B6 | **原子 RMW 实现细节不由声明面推断** | `ADR-CEP-17` 决策 6（ProtoGen 局限 L2）| ⛔ 声明面**不**描述 atomic 的实现 |
| B7 | **协议中立** | `INV-CEP-07A-IC2`（例外含 schema 的**数据值**）| SSP 面**是数据** ⇒ 合法；通用层**不得**出现协议名 |
| B8 | **瞬态态与私有状态不得泄漏到 Stub 面** | `ADR-CEP-05`（`INV-CEP-05-IC1`）| ⛔ 声明面**只描述稳定态**；⛔ 不得声明瞬态态 |

### 决策 6 —— 接入路径：**SSP 声明 + 手写 adapter + 手写 engine**

**裁定**：走**既有**插件机制接入 —— SSP 面提供稳定态语义，**adapter + engine 仍手写**（per `ADR-CEP-17` 决策 3 + `INV-CEP-05-IC1`），注册走 `ProtocolEngineBase<N>`（`protocol_engine_base.hh:220`）+ `ModuleFactory::registerObject<T>` / `REGISTER_MODULE(T)`（per `ADR-CEP-07` 决策 3，⛔ **不发明**新宏形式）。**交付终点（可判定）**：一个用户自定义协议实例能被**装配**、能被**实验**（产出 `ADR-CEP-06` 的 4 件套）、其稳定态语义**逐格可审**、且**可与既有手写 `*_state_spec.hh` 逐格对账**（V-24-2 的 killer 判据）。⚠️ 交付终点**不含**自动生成瞬态态 / 在飞事务模型 / 自动兼容性判定。
**子项 6.1 · 运行期「未定义转移」的失败语义**（从声明面升级到**执行面**后新出现的失败类）
⚠️ 手写 spec 靠 C++ 默认行为兜住「事件落在 `0xFF` 洞上」；**数据面没有默认行为可兜**。⇒ **裁定**：洞命中 ⇒ **显式违例计数上报 + 该次实验判「不可判」**（⛔ **不**静默跳过、⛔ **不** panic）—— 与档 0「0 被读成结论」同型（`ADR-CEP-20` 决策 6）。
**子项 6.2 · 双真源的收敛判据**
⚠️ 6 份手写 spec 与 SSP 数据面并存，若无收敛判据 ⇒ 永久双轨 ⇒ 漂移温床。⇒ **裁定**：**过渡期以手写面为真源**、SSP 数据面经 V-24-2 的**逐格 diff 闸**对齐；**收敛时点判据 = 该协议的 SSP 数据面被 diff 闸判为「逐格相等」且其实例声明绑定到该 SSP 数据面** ⇒ 满足即视为已迁移（迁移本身**不在**本 ADR 范围，见 §8 F3）。

### 决策 7 —— 显式排除 + 后续 ADR 编号预留

| 排除项 | 理由 | 归属 |
|---|---|---|
| **从 SSP 生成瞬态态 + 在飞事务**（生成器）| `ADR-CEP-18` 决策 1 / 6 排除；T1~T4 **实测全未达**（T2 对 token / HTM 结构性不可达 ⇒ 该路线**只可能覆盖部分协议**）；⚠️ 前置层 **MSD 消息停滞检测缺位**（决策 4 表内唯一「暂无对应」）| **ADR-CEP-26**（另立 + `ADR-CEP-18` 追加 SU **声明取代范围**；⛔ SU 只能承接 / 标注 supersede，**不改写**正文）|
| **协议语义层 hop / 时序 + 引擎 egress 接 fabric** | 撞 `hop_timing_capabilities.hh` J-3 / J-4 现状锁 + **Entry #543 归档裁决**；⚠️ 实际规模远小于措辞（**仅 `chi_rnf` 有 egress + 在飞探针** ⇒ 6/8 零发射、3/8 无独立引擎头 ⇒ 须**收敛到具体实例清单**）| **ADR-CEP-25**（另立；须显式处理与 Entry #543 的冲突）|
| **belief 模型 / 不完整目录知识** | 沿 `ADR-CEP-23` 决策 2 | 已决 |
| **新增 canonical 流 / 新 perm 值 / 新 SharerTracker 种类 / 新 `family` 值** | 决策 5 + 决策 3.2 | 已排除（`family` 的**是否**加值 ⏳ 待决策 3.2）|
| **自动协议兼容性判定** | `ADR-CEP-13` 决策 5 / 6 | 已排除 |
| **具体协议的语义建模** | 决策 1.1 的适用条件 | ArchForge 单向门 |
| **「Stage 1~3」的结束判据** | ⛔ 仓内**无**该判据 ⇒ `ADR-CEP-18` 决策 1/6 的 amendment 生效条件不可判定 ⇒ **改用条件触发措辞**（不依赖 stage 边界）| **ADR-CEP-26** 的义务 |

---

## 3. 选项对比

| 选项 | 结论 | 理由 |
|---|:--:|---|
| **A. 独立 SSP 声明面 + 通用解释器**（⛔ 不扩实例面；adapter / engine 仍手写；**四件排除物零交集**）| ✅ **选中** | 零实例面契约变更（13 必含 + 1 可选不动）⇒ **不动** `test_cep_schema.cc` 的属性数断言；沿两个新声明面先例；「自定义」门槛从「写 C++ 插件」降到「填声明 + 写适配器」；逐格 `basis` 复用现有来源可追溯机制；与 ADR-CEP-26 共用同一 SSP 格式 ⇒ ⛔ 不产生第二真源；**不需要** `ADR-CEP-18` amendment |
| B. 扩 `protocol_instance.schema.json` 加 SSP 内嵌段 | ❌ | 破「13 必含 + 1 可选」契约（`test_cep_schema.cc:443` 机器锁定 `properties == 14`）⇒ 必然触五步链 + 改机器断言；且 SSP（协议描述）与实例（协议实例）语义**正交**，内嵌即耦合 |
| C. 沿用 `*_state_spec.hh` 的 C++ 形态（现状延长）| ❌ | 「自定义」= 写 C++ 头 ⇒ 门槛不变、**问题未解**；逐协议枚举 ⇒ 协议中立与逐格 basis 的机器可审性无法统一 |
| D. 双形态并存（C++ 头 + JSON 声明都当真源）| ❌ | **双真源** ⇒ 漂移风险极高（`ADR-CEP-23`「无双份数据」纪律 + `mesif_state_spec.hh:142-143`「数据只存在这一处」先例）|
| E. 让用户直接写 SSP 的 DSL / 解析器 | ❌ | 撞 `ADR-CEP-18` 决策 1 / 6 的四件排除物；T2 对 token / HTM 结构性不可达 |
| F. 事件词表就地由实现者自创 | ❌ | 「自造 mini 事件 DSL」⇒ 决策 3.1 已冻结该路径 ⇒ 须先补齐来源与扩权规则 |
| G. 来源登记沿用 `RepoDerived` 兜底用户协议 | ❌ | `RepoDerived` 语义 =「本仓 / 跨仓已签锚点或本仓推导」⇒ 用户协议**不是**本仓推导 ⇒ 语义误标；且把「用户自创」伪装成「已签推导」⇒ 违反 fail-closed 的诚实原则 ⇒ 决策 4 取 `UserDefined` 档 |

---

## 4. 后果 / 代价

**正面** — ①「用户自定义协议」从「写 C++ 插件」降为「**填声明 + 写适配器**」⇒ 打开 CEP 的自定义语义；②**零实例面契约变更** ⇒ 不动 `protocol_instance.schema.json` 与其机器断言；③逐格 `basis` 复用现有 `RefKind`（**非冻结面**）⇒ 用户协议同受「来源效力可机判」约束且**不被伪装成已签推导**；④与 ADR-CEP-26 **共用 SSP 格式** ⇒ ⛔ 不产生第二真源；⑤归口论证完整（机制/语义二段式 + 三条反向先例已处理）⇒ 不与台账归属列打架。

**负面 / 代价** — ①**表达力上限被明确**：终点是「稳定态语义可声明 + 可执行」，⛔ 不覆盖瞬态态 / 在飞事务（ADR-CEP-26 的事）；②逐格 `basis` 对用户是负担 ⇒ 决策 4 的 `UserDefined` 档 + 「`ref` 可空、其余四字段必填」是**部分**缓解（⛔ 非全部）；③**两个维度冻结为未定义** ⇒ **S1 在其补齐前不可实施** ⇒ 排期须把它们当**前置**而非并行项；④**两份 SSP 表达面并存期**：6 份手写 spec **不迁**（迁移 = 6 协议 × 逐格 basis 重导 ⇒ 大工程 + 冻结面风险）⇒ 须显式定位（前者 = 实现侧载体，后者 = 声明侧）+ 逐格 diff 闸（决策 6.2）；⑤新增一处需同步的载体（声明面 + schema + spec + 闸 + 快照登记）⇒ 漂移面 +1；⑥**「可执行语义面」是新物种** ⇒ G1 / G10 声明面范式**不适用** ⇒ 估时/风险不得按声明面写（决策 1.2）。
**边界情况**（⛔ 须在实施阶段以判据覆盖，不得静默通过）

| # | 边界 | 期望处置 |
|---|---|---|
| E1 | **空 / 退化 SSP**（0 状态 / 0 事件 / 全 `0xFF` 洞表）| loader **fail-closed**（带红因签名）；⛔ 不得静默通过 |
| E2 | **id 冲突**（撞既有 8 实例 id，或两用户协议互撞）| schema pattern 只管形态不管唯一性 ⇒ 须**装配期唯一性检查** |
| E3 | **无源协议** | 决策 4 的 `UserDefined` 档解 fail-closed 死锁；⛔ 不得落回 `RepoDerived` 伪装（⇒ 诚实性依据见决策 4 的 `mesif_state_spec.hh:103-108` 佐证）|
| E4 | **规模上限**（state × event 表增长）| 须声明上限 + 触发式扩容判据（先例：LWC 32-port cap · sharer 位图 64-bit 只映射 4 bit + `ADR-CEP-21`）|
| E5 | **双写窗口**（6 份手写 spec 与 SSP 面并存）/ **多用户版本并存**（两份 SSP 声明同一协议的不同版本）| 须配**逐格 diff 闸**（V-24-2）+ 显式真源定位声明（决策 6.2）；版本语义与 `ADR-CEP-11` 的关系 ⏳ 待决策 3.2 |
| E6 | **新文件冻结面归属** | `FROZEN_GLOBS` 是**显式文件名清单**（仅 `docs/architecture/cep/*.md` 有「新文件自动入集」口径）⇒ SSP schema / spec **不会自动入集** ⇒ 本 ADR 取「**显式入集**」（新 spec 承载契约语义 ⇒ 走五步链）⇒ ⛔ 沉默 = 裸奔或意外膨胀 |
| E7 | **解释器错误路径**（数据合法但运行期事件落在 `0xFF` 洞）| 决策 6.1（违例计数 + 不可判）|

**风险** — **R1 冻结面膨胀**（每新增声明面/spec 进 M1 集 ⇒ 五步链成本上升）· **R2 双形态漂移**（改 SSP 面却以为改了已实现协议语义 ⇒ **静默假绿** ⇒ 由 V-24-2 兜住）· **R3 归口判权被挑战**（诉求实为「具体协议建模」⇒ 由决策 1.1 适用条件显式兜住）· **R4 用户预期落差**（期望「填完声明就得到带瞬态态的并发协议」⇒ 终点达不到 ⇒ 须在 backlog 草稿与交付说明中显式声明终点）· **R5 翻转自己埋的闸**（新增 ADR ⇒ 决策块快照须增行否则 R-d 红；新 schema/spec 入冻结集 ⇒ manifest `artifact_count` 变 ⇒ 五步链 ⇒ **两项须与本 ADR 同批落地**）。

---

## 5. 与上游不变量 / 判据的关系（本 ADR **不新造** invariant 编号）

> **口径**：同一约束挂两套编号 = 第二套判据标准 ⇒ ⛔ 零新造 `INV-CEP-24-*`。

| 本 ADR 的约束 | 复用编号 | 关系 |
|---|---|---|
| SSP 面**协议中立**（通用层无协议名；声明面作为**数据值**合法）| `INV-CEP-07A-IC2`（例外明文含「capability schema 的数据值」）| 本 ADR 把例外**同型**扩展到 SSP 数据文件（决策 2.1）⇒ ⛔ **owner ADR（`ADR-CEP-07A`）须追加 Status Update 留痕**（读 owner ADR 的人须知道例外已扩）⇒ 登记为 §7 C11 |
| 实例声明面（**13 必含 + 1 可选** = `properties` 14）**不动** | `INV-CEP-12-IC1` + `test/test_cep_schema.cc:443` | ⛔ 不碰该面 ⇒ 该不变量的取值与断言均不变 |
| canonical **10 流**一次定义 | `CEN-Ib1` | 决策 5 B1 的继承源 |
| `perm` **4 值锁** + atomic 走 `request` 独立属性 | `CEN-Ib11` | 决策 5 B2 的继承源 |
| Stub **只暴露稳定态**，瞬态态与私有状态住插件内部 | `INV-CEP-05-IC1`（`ADR-CEP-05:164`）| 决策 5 B8 的继承源 |
| 装配期通道依赖图无环为必过项 | `INV-CEP-09-IC1`（`ADR-CEP-09:125`）| 与 ADR-CEP-25 相关；本 ADR ⛔ 不新增依赖边 |
| **HTM 排除** + token / HTM 私有状态归**插件内部** | `ADR-CEP-17` 决策 5（**V 级判据**，无独立 INV 编号）+ 决策 3 | 决策 5 B4 / B5 + 决策 6 的依据 ⇒ ⛔ 不新造编号 |
| 协议**生成器**不在 Stage 1~3 | `ADR-CEP-18` 决策 1 / 6（无独立 INV 编号；其 §3 写死约束 + V-18-1）| 本 ADR **不动**该决策 |

---

## 6. Verification（前瞻判据 · 可勾选 —— **不是**已跑完的实测日志）

> **口径**：每条给**载体** + **反向 fixture（毒化 ⇒ 必红）** + **归因 id**；归因 id 一律**复用 owner 编号**（§5）—— **零新造 id**。⛔ 载体尚未存在者**如实标注**「待落地」。

| # | 判据 | 载体 | 反向 fixture（毒化 ⇒ 必红）|
|---|---|---|---|
| **V-24-1** | SSP 面**与** `protocol_instance.schema.json` **零耦合**（实例面 `properties` 仍 == 14 / `required` 仍 == 13；SSP 面**不进**实例面）| `test/test_cep_schema.cc:443`（既有断言）| 把 SSP 字段塞进实例面 schema ⇒ `properties == 14` 必红 · 归因 `INV-CEP-12-IC1` |
| **V-24-2** | ⭐ **往返等价（killer 判据）**：用 SSP **数据面**表达一个既有协议（建议 MESIF），机判其 transition 表与 `mesif_state_spec.hh` **逐格相等**（含 `0xFF` 空洞与逐格 `Basis`）⇒ 证明「数据面表达力 ≥ 手写面」| 待落地（loader + 逐格 diff 用例）· 既有对照面 = `mesif_state_spec.hh` 的 `kTable` | 改 SSP 数据面一格 ⇒ 必红；⛔ **反向**：手写面改一格而数据面未改 ⇒ 亦必红（⇒ **双向**）· 归因 **无**（新判据，owner = 本 ADR）|
| **V-24-3** | SSP 面**协议中立**（通用层无协议标识符；数据文件作为第四类允许面被**逐字枚举**）| 待落地（字面清单扫描）· 既有第二事实载体 `test/test_cep_contracts_crosscheck.cc` | 通用层出现协议名 ⇒ 必红 · 归因 `INV-CEP-07A-IC2` |
| **V-24-4** | `perm` 投影取值 ⊆ **4 值锁**（⛔ 无第 5 值；用户可写**子集**）| 待落地（SSP 面校验 + 装配闸）| 出现第 5 个 perm 值 ⇒ 必红 · 归因 `CEN-Ib11` |
| **V-24-5** | 声明面**不表达** belief / token / atomic 实现细节 / **瞬态态**（决策 5 B4/B5/B6/B8）· ⛔ **无烘焙脚本 / 无生成产物 / 格内无条件表达式串**（决策 1.3 的第五条排除）| 待落地（字面清单扫描，同 V-24-3 形态）| 出现 belief / token / 瞬态态字段 ⇒ 必红；出现条件表达式 / 烘焙产物 ⇒ 必红 · 归因 **无**（守门判据）|
| **V-24-6** | **声明侧 ≠ 实现侧**（R2 防线）+ **id 全局唯一**（E2）| 待落地（双向零 orphan **或** 显式「未绑定」登记 + 装配期 id 唯一性检查）| 误绑已实现实例 / id 撞既有实例 ⇒ 必红 · 归因 **无**（守门判据）|
| **V-24-7** | **来源登记**：`UserDefined` 档未登记 id ⇒ **fail-closed**；`ref` 可空但其余四字段必填 | 待落地（`source_registry.hh` 第 4 档 + `sources.json` + 载体自足白名单）· 既有 fail-closed 面 = `source_registry.hh:97-100` | 移除一个 `UserDefined` id ⇒ 必红；`note` 置空 ⇒ 必红 · 归因 **无**（守门判据）|
| **V-24-8** | **空 / 退化 SSP** loader **fail-closed**（E1）| 待落地（loader 红因签名 + 反向 fixture）| 提交 0 状态 / 全洞 SSP ⇒ 按**正确原因**红（⛔ 非「rc≠0」）· 归因 **无**（守门判据）|
| **V-24-9** | **治理同步**：决策块数登记进 R-d 快照；SSP 新 spec / schema 的冻结归属为**显式入集** | `test/cep_decision_block_snapshot.json`（现 26 份 / 145 块）+ `scripts/test/cep_decision_block_check.py` · `scripts/test/cep_freeze_check.sh` | 快照漏登本 ADR ⇒ R-d 必红；新 spec 未入冻结集 ⇒ freeze 必红 · 归因 **无**（治理判据）|
| **V-24-10** | ⭐ **措辞禁令**（决策 2.3 的机器面）：SSP 面 / loader / ADR **不得**出现「保证无死锁」·「保证无违例」·「保证兼容」类断言 | 待落地（措辞扫描面 + **字面清单**）| 写入该类断言 ⇒ 必红 · 归因 **无**（守门判据）|
| **V-24-11** | **洞命中 = 不可判**（决策 6.1）：运行期事件落在 `0xFF` 洞 ⇒ 产出**违例计数**且该次实验判「不可判」，⛔ 不得静默跳过 | 待落地（违例计数载体 + 实验判定面）| 静默跳过 ⇒ 必红（违例计数不增）· 归因 **无**（守门判据）|
| **V-24-12** | **回归**：既有 8 实例行为**逐字不变**；全量 ctest + `scripts/test/cep_*.sh` 零红 | 既有 `scripts/test/cep_*.sh`（55 个）+ `test/cep_*.py`（14 个）+ ctest | 任一既有实例行为变更 ⇒ 必红 · 归因 **无**（回归判据）|
| **V-24-13** | ⭐ **守护决策 3 的冻结**（oracle 指出本文的唯一断点：12 条判据对决策 3 **零守护**）：SSP 面的**事件集 ⊆ 已登记的事件词表来源**（⛔ 不得出现未登记的事件词表）· **`family` ⊆ 3 值域**（⛔ 不得出现第 4 个族值）| 待落地（字面清单扫描 · ⛔ 非开放集表述）· 既有对照面 = `protocol_family.hh:53`（`kProtocolFamilyCount = 3`）+ `:113`（`static_assert(kProtocolFamilyCount == 3)`）| 出现**未登记的事件词表** ⇒ 必红；出现**第 4 个 `family` 值** ⇒ 必红 · 归因 **无**（守门判据；⛔ 不挂 invariant 编号）|

> **诚实边界**：V-24-2 ~ V-24-12 的载体**在本 ADR 签发时全部尚未落地**（⛔ 属实施阶段义务）⇒ ⛔ 本章**不得**被读成「已具备判别力」；其当前价值是**边界声明**（钉死「自定义协议能做什么 / 不能做什么」），由评审 + 后续实施落地。⚠️ V-24-2 是**唯一**能证明「数据面表达力 ≥ 手写面」的判别性证据；⛔ 其余判据只证明「边界未被越过」。

---

## 7. 签发前置 checklist（治理同步面 · 逐条勾）

> **形态**：照抄 `ADR-CEP-18` SU ① 的「签发前置」形态。⛔ 本清单是**签发前**义务，⛔ 不是实施期可选项。

| # | 义务 | 载体 / 命令 | 状态 |
|---|---|---|---|
| C1 | metis 1 轮 gap 分析已处置 | 本稿（18 条 findings 逐条落点 · 审稿报告 §1.2）| ✅ 已处置 |
| C2 | **oracle** 审查 + **签发凭据显式声明**（⛔ **签发 ≠ 可实施**：决策 3 两维度未定义 ⇒ S1 待 §8 F5 补齐，形态照 `ADR-CEP-18` SU ③「签发凭据显式声明」）| 审稿报告 §2（判定行原文 `判定: APPROVE`）· 本 ADR 文末 `## Status Update` 的「签发凭据」段 | ✅ **oracle 已处置**（3 项 must-fix 全落）· ⏳ **签发凭据段待落** |
| C3 | **critic** 审查（与既有 ADR / 契约冲突）| 审稿报告 §3（判定行原文 `APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**）| ✅ **已处置**（2 SHOULD_FIX + 4 NIT 全落）|
| C4 | `ADR-CEP-NUMBER-MAP` 增 **4 行**（**CEP-23 补登记** —— 其签发 commit 未带该行 + **CEP-24** + **CEP-25 / CEP-26** 预留 `🟡 待起草`，先例 = `CEP-10` 无文件亦登记）+ ⭕ **KPI 预算块不变**（**10 / 14 / 14** 计的是 OpenSpec change 数 ⇒ 新增 ADR 不占 change slot）| `ADR-CEP-NUMBER-MAP.md` §2 决策 1 表 + 文末 SU 2026-11-26 | ✅ **已落**（architect 域 · `docs/adr/`；随产物 commit 同批）|
| C5 | 决策块数登记进 **R-d 快照**（26 份 / 145 块 ⇒ 27 份 / 152 块）+ 登记进 `decision_adrs`（未登记即红）| `test/cep_decision_block_snapshot.json` · `test/cep_adr_structural_deferrals.json`（均 builder 域）| ⏳ 待办 |
| C6 | 冻结面五步链（ADR 在 `FROZEN_GLOBS` 内 ⇒ **新文件自动入集**）| 台账 Entry → 产物 commit → `--update --authorized-by "Entry #N"` → 清单单独 commit → 无参复验 rc=0（`docs/guide/cep-usage.md §12.6`）| ⏳ 待办（**台账 Entry 属 planner 域**）|
| C7 | `openspec validate --specs --strict` ⇒ **CEP 前缀 spec 失败数 == 0**（实测基线：141 份中 55 份红**全为非 CEP** ⇒ `cep-*` 50 份全绿）· `openspec validate --changes --strict` ⇒ 无 active change | `openspec validate --specs --strict`（⛔ **裸** `openspec validate --strict` 恒为 `Nothing to validate` ⇒ **空转**，不可作验收证据，per `ADR-CEP-22` SU 口径）| ⏳ 待办 |
| C8 | 关联 change 登记 | `backlog: cep-user-defined-ssp-declaration`（本文元数据已写）| ✅ 已登记 |
| **C9** | ⭐ **owner ADR 留痕**（critic SHOULD_FIX ①）：决策 2.1 扩展了 `INV-CEP-07A-IC2` 的**例外集**（「例外**仅** Plugin 内部与 capability schema 的数据值」→ 增 SSP 声明面数据文件）⇒ 该句是**冻结面内**的签发 invariant 文本 ⇒ ⛔ 须为 **`ADR-CEP-07A` 追加 Status Update** 标注「例外扩展，**非新增**」（先例 = `ADR-CEP-05:164` 的 `INV-CEP-05-IC1` **补落**三段式：来源 + 一手依据 + 落位说明）⇒ ⛔ 否则读 owner ADR 的人不会知道例外已扩 | `docs/adr/ADR-CEP-07A-06bis-artifact-disposition.md` 文末 SU（**同批**走 C6 五步链）| ✅ **已落**（architect 域 · `docs/adr/`；随产物 commit 同批）|
| **C10** | **载体文本同步**（oracle NIT①② + critic NIT）：① `include/tlm/cep/source_registry.hh:13`（兜底注释）+ `:27-28`（「三档唯一真源」表述）随第 4 档同步 · ② `include/tlm/cep/AGENTS.md:41` 铁律 2 文本增「SSP 声明面数据文件 = 第四类允许面」· ③ 根 `AGENTS.md:7` 的「23 份决策 ADR」**本 ADR 签发后变 24** ⇒ 须更新 · ④ 决策 4 的 `cep_refkind_coverage` / `cep_basis_source_kind` 两 spec 文本同步（实施期义务）| 三个载体文件（⛔ **均不在 `FROZEN_GLOBS`** ⇒ 无五步链；但 `include/tlm/cep/AGENTS.md` 在根 `AGENTS.md` ARCHIVES 子目录清单内 ⇒ 须同步该清单）| ⏳ 待办 |

---

## 8. 关联 ADR / 后续

**关联（依赖）**：`ADR-CEP-00`（决策 1.1 + SU 2026-11-11/12）· `-02`（决策 5 B1/B2）· `-05`（决策 5 B8 + 决策 6）· `-07`（决策 6）· `-09`（`INV-CEP-09-IC1`）· `-12`（决策 2 + 决策 5 B3）· `-13`（决策 6 / 7）· `-17`（决策 5 B4/B5/B6 + 决策 6）· `-18`（§1.2 + 决策 1.3 + 决策 7）· `-20`（决策 1.1 + 决策 7）· `-23`（决策 7 + §6 判据形态先例）

**后续（⛔ 本 ADR 不含，另立）**
| # | 议题 | 触发条件 / 阻塞 | 归属 |
|---|---|---|---|
| **F1** | **ADR-CEP-25**：协议语义层 hop / 时序 + 引擎 egress 接 fabric | 撞 J-3/J-4 现状锁 + **Entry #543 归档裁决** ⇒ 须显式处理该冲突；⚠️ **须收敛到具体实例清单**（仅 `chi_rnf` 有 egress + 在飞探针；6/8 零发射、3/8 无独立引擎头）；⚠️ 证据**档位声明**（禁档 0 活性冒充满档，per `ADR-CEP-20` 决策 6）· J-9 的**第三轴**（「引擎是否参与」）落位 · `INV-CEP-09-IC1` 新边无环论证 · `engine_capabilities` egress 字段翻转 + J-04 配套机检 | architect |
| **F2** | **ADR-CEP-26**：SSP → 插件生成器（瞬态态 + 在飞事务）| 须以「新 ADR 收窄 + `ADR-CEP-18` 追加 SU **声明取代范围**」形态 amendment 决策 1 / 6（⛔ SU 只能承接 / 标注 supersede，**不改写**正文）；须**显式 supersede** gap 台账 §5.1 的 T1~T4 复评结论；**T2 的结构性排除（HTM / token 永远手写）原样继承**；⛔ 前置层 **MSD 缺位** ⇒ 缺位时**不立项**；⭐ 四元组（引擎状态集合 + perm 投影 + 在飞事务不变式 + 转发序区分）须显式裁决 **T-C05（State Set 对偶性）** 的承载元素（现有四元组**无**承载）+ 对接既有 `kTransientStateCount` seam + 写入 `INV-CEP-05-IC1` 不泄漏约束 | architect |
| **F3** | **6 份 `*_state_spec.hh` → 声明面形态的迁移** | ⛔ 本 ADR **不迁**；过渡期真源定位 + 收敛判据见决策 6.2 | planner 排期 · architect 判权 |
| **F4** | **档 2（协议级证据面）扩面** | 与 F1 强相关；既有 `cep-tier2-second-family-tilelink` 已拆分承接第 2 族 | planner / builder |
| **F5** | **事件字母表来源 + 用户可写键子集 / `family` / `protocol_version`**（决策 3 的两个冻结未定项）| ⛔ **S1 的实施前置**（不可由实现阶段自创）；裁决须**显式回答两案对比**：① 事件词表 = **新建跨协议词表** vs **复用既有引擎事件集**（`mesif_protocol_engine.hh:189` 的 6 事件词表 / `cxl_state_spec.hh:69` 之一）② `family` 若加值 = **三层同批变更**（schema enum + `protocol_family.hh:43-53` 枚举与常量 + `test_cep_protocol_bridge_contracts.cc` 核对）⇒ **五步链成本**须在裁决中亮出 | architect |

---

## 9. 修订记录

> **变更史**: 见 `.rddf/roadmap/objectives/obj-cep-platform.md` §11 台账（授权记录单一真源）+ `.rddf/reviews/ADR-CEP-24-user-defined-ssp-declaration-review.md`（审稿过程）。

---

## Status Update（2026-11-26）—— **签发**（v1.0）

> **性质**：追加式（per `AGENTS.md`「**ADR 不可变 + Status Update**」先例）—— ⛔ **§1 ~ §9 正文一律不改**；唯一例外是文首 `> **状态**:` 元数据行（唯一豁免行）+ 本段。
> **依据**: **用户指令**「自主推进：先做第 0 步，再切 architect 做第 1 步，最后切 planner 做第 2 步，最后切 builder 实施」· **metis 1 轮**（✅ 18 条 findings 逐条处置）· **oracle 1 轮**（✅ 判定 `APPROVE`，3 项 must-fix 全落）· **critic 1 轮**（✅ 判定 `APPROVE_WITH_CONDITIONS`，`mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**，2 SHOULD_FIX + 4 NIT 全处置）
> **审稿报告**: `.rddf/reviews/ADR-CEP-24-user-defined-ssp-declaration-review.md`（metis §1 + oracle §2 + critic §3 + 收口清单 §4；**过程日志只在此处**，不进本文正文）

### ① 签发凭据（**显式声明** —— per `ADR-CEP-18` SU ③ 同型形态）

| # | 凭据 | 状态 |
|---|---|---|
| 1 | metis 1 轮 gap 分析 | ✅ 已处置（18 条 findings 逐条落点，审稿报告 §1.2）|
| 2 | **oracle** 1 轮（目标场景会怎么坏）| ✅ 判定 `APPROVE`（3 项 must-fix 全落）|
| 3 | **critic** 1 轮（与既有 ADR / 契约冲突）| ✅ 判定 `APPROVE_WITH_CONDITIONS`（**0 BLOCKER** · 2 SHOULD_FIX + 4 NIT 全处置）|
| 4 | 四要素齐（元数据 / 选项对比 ≥3 行 / 独立后果章 / 前瞻 Verification）| ✅ |
| 5 | 归因 id **零新造**（§5 全部复用 owner 编号）| ✅ |
| 6 | 关联 change 已登记 | ✅ `backlog: cep-user-defined-ssp-declaration` |
| 7 | 审稿报告已落 + 本文指针已写 | ✅ |
| 8 | ⭐ **签发 ≠ 可实施** | ✅ **显式声明**：**决策 3 的两个维度（事件字母表来源 / 用户可写键子集 + `family` + `protocol_version`）仍未定义** ⇒ **S1 待 §8 F5 补齐后方可实施** ⇒ ⛔ 任何「CEP 已支持用户自定义协议」的表述**在 F5 闭合前均不成立**；守护判据 = **V-24-13** |

### ② 本次双审的**实质 delta**（相对 v0.1 初稿）

| 来源 | delta |
|---|---|
| **metis** | ① 新增 **§1.3 与既有裁决 / 缺口台账的对齐**（7 行映射表）② 决策 1.1 归口改**二段式**（机制 / 语义内容）③ 决策 1.3 **四件排除物逐条声明** ④ **决策 2.1** 铁律 2「第四类允许面」⑤ **决策 2.3 校验深度声明**（形态 + 引用闭环；⛔ 不承诺语义）⑥ **决策 3** 两维度**冻结为未定义** ⑦ **决策 4** `RefKind::UserDefined` 第 4 档 ⑧ **决策 6.1** 洞命中 = 违例计数 + 不可判 ⑨ **决策 6.2** 双真源收敛判据 ⑩ **V-24-2** 往返等价 killer 判据 ⑪ **V-24-10** 措辞禁令 ⑫ **V-24-11** 洞命中不可判 ⑬ **V-24-12** 回归 ⑭ **§7 签发前置 checklist**（9 项）|
| **oracle** | ① **V-24-13**（守护决策 3 —— 此前 12 条判据对决策 3 **零守护**）② 决策 1.3 改用 `ADR-CEP-18` 决策 6 **原文词「生成器」** + **第五条「烘焙 / 常量表编译」排除** + 显式继承 `V-18-1` 的文档层判别力上限 ③ 决策 4 增「`UserDefined` = **无锚点格的兜底档**」+ 引 `mesif_state_spec.hh:103-108`（空 ref ⇒ 隐式 `RepoDerived` = 仓内现状恰是本文否决的伪装 ⇒ 本决策是把它**显式化**）④ **C2** 签发凭据并入「签发 ≠ 可实施」|
| **critic** | ① **C9** owner ADR（`ADR-CEP-07A`）**Status Update 留痕**（`INV-CEP-07A-IC2` 例外集扩展；先例 = `ADR-CEP-05:164` 的补落三段式）② **C2 / 元数据 / 审稿报告** 三处审查状态对齐 ③ **C10** 载体文本同步（`source_registry.hh` 注释 + `AGENTS.md` 铁律 2 + 根 `AGENTS.md` 计数 + 决策 4 两 spec 指针）④ §7 编号连续化（C9 补位）⑤ 审稿报告 §0 快照刷新 |

### ③ 签发后的**未决义务**（⛔ 不得当作已完成）

| 义务 | 归属 | 落点 |
|---|---|---|
| 台账 Entry（冻结面授权记录）| **planner** | `.rddf/roadmap/objectives/obj-cep-platform.md` §11 |
| 产物 commit + `--update --authorized-by "Entry #N"` + 清单单独 commit + 无参复验 rc=0 | **builder** | §7 C6（五步链）|
| `ADR-CEP-NUMBER-MAP` 4 行 + KPI 预算块 | **builder**（`docs/adr/` 随产物同批）| §7 C4 |
| `ADR-CEP-07A` owner SU 留痕 | **builder**（同批）| §7 C9 |
| R-d 快照（27 份 / 152 块）+ `decision_adrs` | **builder**（`test/`）| §7 C5 |
| 载体文本同步 4 项 | **builder** | §7 C10 |
| **决策 3 两维度的裁决**（事件字母表来源 / 用户可写键子集 / `family` / `protocol_version`）| **architect** | §8 F5（⛔ **S1 的实施前置**）|
| 本 ADR 的**实施**（SSP 声明面 + 通用解释器 + loader + 闸）| **builder**（经 planner 立项）| §8 F5 闭合后 |

---

## Status Update（2026-11-26 · 第二则）—— §8 **F5 的「事件字母表」维度已裁**（决策 3.1 的一半闭合）+ **表达力范围的事实登记**

> **性质**：末尾追加 SU（append-only）。⛔ **§1 ~ §9 正文与上一则 SU 逐字未变**；⛔ **新增 invariant 数 = 0**；⛔ **不改任何既有决策**。
> **上游**：`CP-Q-1a` 裁决记录 `.rddf/reviews/cep-CP-Q-1a-adjudication.md`（**已 ratify** 2026-11-26 · 用户批准 R1~R4）· oracle 1 轮 `APPROVE`（3 must-fix 全落）· objective `obj-cep-custom-protocol` 的 `CP-Q-1a`

### ① 决策 3.1 的「事件字母表来源」维度 → **已裁**（`ADR-CEP-24` 的 F5 现只剩「键子集 + `family` + `protocol_version`」）

| 项 | 裁决 |
|---|---|
| **来源** | **新建**（⛔ 不复用任何既有事件集）—— 三份事件式 `*_state_spec.hh` 的词表**互不兼容**（MESIF **6** / TileLink **4** / CXL-2.0 **17** = `kLocalEventCount 14` + `kRemoteEventCount 3`，`cxl_state_spec.hh:115-118`），复用任一份都在表达力或 opcode 粒度可移植性上失败 |
| **扩权方** | **architect**（核心锚新增 / 「无等价核心锚」的私有事件批准）+ **「已批准私有事件先例库」摊销**（已批准者入库，后续 SSP 复用免批）|
| **形态** | **封闭核心锚（初版 14 个）+ 受控私有事件**（每个私有事件须：① 映射到 canonical 10 流 ② 指明等价核心锚或须 architect 批准 ③ 名字逐字断言 ④ **原子性**（⛔ 禁引用/组合其他私有事件）⑤ 「无等价」占比 > 半数 ⇒ 触发锚集复审）|

> **14 个核心锚**：`ReadShared` `ReadUnique` `Write` `WriteNoAlloc` `Upgrade` `SnoopShared` `SnoopUnique` `SnoopInvalidate` `EvictDirty` `EvictClean` `Cap` `Grow` `Prune` `Report`（⛔ 新增须 architect 裁决；`CP-I-2` 时按实际协议补）

### ② ⭐ **表达力范围的事实登记**（本条是 F5 裁决的**副产物**，§0.1 与 V-24-2 的表述边界据此收窄）

| 层 | 事实 | 实测锚点 |
|---|---|---|
| **体裁**（有 `State × Event` 转移表）| **3 / 6** —— `mesif`（6 事件）· `tilelink_c`（4）· `cxl_2_0`（17）| 其余 3 份 `enum class Event` = **0 命中** 且 `transition\|Transition` = **0 命中** ⇒ `cxl_dcoh_state_spec`（三视图状态空间 `:72/76/79`）· `nvlink_sharp_state_spec`（聚合语义 `:223-329`）· `ualink_inc_state_spec`（网内计算绑定 `:103-582`）**不是转移表** |
| **按 §2 决策 2 已声明的格形态**（`transition[state][event]` + `0xFF` 空洞 + 逐格 `Basis`）的**干净覆盖** | **2 / 6** —— `mesif`（`uint8_t` + `0xFF`，`mesif_state_spec.hh:132`）· `cxl_2_0`（同形）| ⚠️ **`tilelink_c` 的格是 `Transition{kind, target_mask, basis, pending, ref, note}`**（`tilelink_state_spec.hh:131-139`，`target_mask` = **3 位掩码**以承载 `Cap` 的「源不定」）⇒ 需「**掩码格**」扩展 |

⚠️ **表述纪律（随本 ADR 的任何引用传播）**：
- ⛔ **不得**把「表达力 ≥ 手写面」（V-24-2）读成「6/6」—— V-24-2 原文只承诺「表达**一个**既有协议（**建议 MESIF**）」（§6），本 SU 只是把**隐含范围写明**，⛔ **不新增收窄**；
- ⛔ **不得**把「三份转移表**形状相同**」读成**格级同构**（格载荷不同，见上表第二行）；
- ⇒ 后续 `CP-I-2` 的表达力表述**须**用「**3/6 体裁 / 2/6 干净覆盖**」；「掩码格扩展」（TileLink）属 **contract 面** ⇒ 归 `CP-I-2` 的 design/AC，⛔ 不在本 ADR 裁定。

### ③ 边界（本 SU 不改的东西）

- ⛔ **不改**决策 1 ~ 7 的任何结论（尤其决策 1.3 的五件排除物、决策 5 的 B1~B8、决策 7 的排除项）；
- ⛔ **不裁**决策 3.2 的另一维（键子集 + `family` + `protocol_version` ⇒ 仍由 `CP-Q-1b` 待裁）；
- ⛔ **不落 contract**（锚集常量 / 私有事件 schema / 掩码格 / `flow` 校验 ⇒ 均归 `CP-I-2`）；
- ⛔ **不改** §7 的签发前置清单（本 SU 不新增签发义务；C4/C5/C6/C9/C10 的落盘状态见各自行）。

**关联**：`CP-Q-1a` 裁决记录（`.rddf/reviews/cep-CP-Q-1a-adjudication.md` · **已 ratify**）· 台账 Entry（冻结面授权，随本 SU 同批落）· objective `obj-cep-custom-protocol` 的 `CP-Q-1a`（闭合）/ `CP-Q-1b`（仍待裁）/ `CP-I-2`（解除阻塞）

## Status Update（2026-11-26 · 第三则）—— 决策 3.2 的**三项已裁** + §6 **V-24-13 的取值域**更新（3 → 4）

> **性质**：末尾追加 SU（append-only）。⛔ **§1 ~ §9 正文与前两则 SU 逐字未变**；⛔ **新增 invariant 数 = 0**；⛔ **不改 §2 决策 1~7 的任何结论**（决策 3.2 是「冻结未定义」⇒ 本 SU 是把该冻结**按裁定填上**，⛔ 不是改决策）。
> **上游**：`CP-Q-1b` 裁决记录 `.rddf/reviews/cep-CP-Q-1b-adjudication.md`（**已 ratify** 2026-11-26 · 用户批准 R1~R4）· oracle 2 轮（首审 `REJECT` → 8/8 闭合 → 复审 `APPROVE`）· objective `obj-cep-custom-protocol` 的 `CP-Q-1b`

### ① 决策 3.2 的三项 → **已裁**（`ADR-CEP-24` §8 **F5 全部闭合**）

| 项 | 裁决 |
|---|---|
| **Q1 用户可写键子集** | **自由 5**（`id` / `adapter` / `perm` / `atomic` / `consistency_labels`）+ **受限 6**（`flow_support` / `ordering_assumption` / `vc_binding` / `sharer_tracker` / `status` / `combination_capabilities` —— 用户可写但各有**校验面**）+ **框架 1**（`family`）+ **待裁 0**（`protocol_version` 见 Q3）|
| **Q2 `family`** | **加第 4 值 `user-defined`** —— 成本 **6 处**（`protocol_instance.schema.json` 的 enum〔**冻结面**〕+ `protocol_family.hh` 的 enum / `kProtocolFamilyCount`(3→4) / `static_assert`(=4) / `kProtocolFamilies[]` / `protocol_family_name` 的 `switch`）+ **新增** `static_assert(UserDefined == 4)` |
| **Q3 `protocol_version`** | **`"user:<ssp-id>"` 前缀 + 两分支校验**（在锁表内 **或** `^user:[a-z][a-z0-9_]*$` 且 id ∈ `ssps.json`）—— 见 **`ADR-CEP-11` 的 SU(2026-11-26)** |

### ② ⭐ §6 **V-24-13 的取值域**更新（**正文不改** · 以本段为准）

§6 的 **V-24-13** 原文含「**`family` ⊆ 3 值域**（⛔ 不得出现第 4 个族值）」—— 加第 4 值后该判据**必红**。⇒ **自本 SU 起**，V-24-13 该半句以如下文本为准：

> **`family` ⊆ 4 值域**（`industrial` / `ruby-slicc` / `academic` / **`user-defined`**）（⛔ 不得出现第 5 个族值）

⚠️ 该改写**不在正文**（§6 逐字不变）⇒ **读 §6 者须并读本段**；⚠️ 判据的**其余半句**（「SSP 面事件集 ⊆ 已登记的事件词表来源」）**零变更**。

⚠️ **V-24-13 的「载体」列亦随之陈旧**（critic NIT ①）：其原文引「既有对照面 = `protocol_family.hh:53`（`kProtocolFamilyCount = 3`）+ `:113`（`static_assert == 3`）」—— **批 2** 把该常量改 4 后，该「= 3」锚**仅作历史**；⛔ 读载体列者须并读本段（判据期望值 = 4 值域）。

### ③ 边界

- ⛔ **不改**决策 1~7（尤其决策 1.3 的五件排除物、决策 5 的 B1~B8、决策 7 的排除项）；
- ✅ **决策 7 的 ⏳ 由此闭合**（critic NIT ②）：其排除行「新 `family` 值 ⇒ 已排除（⏳ 待决策 3.2）」中的 ⏳ **已由本 SU 闭合** ⇒ 「新 `family` 值」从「排除」转为「**已裁：加 `user-defined`**」（⛔ 该行原文不改，以本句为准）。
- ⛔ **不落 contract**（键划分的 schema 化 / `family` 加值 / `user:` 前缀均属**批 2** 的 change）；
- ⛔ **不改** §7 签发前置清单（本 SU 不新增签发义务）；
- ⚠️ **本裁决只在「批 2」生效** —— 批 1（声明面）已归档且 SSP **不绑定 `protocol_instance`** ⇒ ⛔ 不要把本 SU 读成「批 1 有缺口」。

**关联**：`CP-Q-1b` 裁决（已 ratify）· **`ADR-CEP-11` SU(2026-11-26)**（决策 3 + IC1 + 决策 5）· **`ADR-CEP-12` SU(2026-11-26)**（`family` 域）· 台账 Entry（冻结面授权，随本 SU 同批落）

---

## Status Update（2026-11-27 · 第四则）—— 元数据「关联 change」**指针回填**（append-only，⛔ 无决策变更）

> **性质**：纯**指针回填**（per `ADR-CEP-12:749-753` 的「`backlog:` 占位回填」先例）。⛔ 不 reopen 任何决策 · ⛔ 不改 §1~§9 与前 3 则 SU · ⛔ 不新增 invariant 编号。
> **原占位**（本文头部）：`关联 change: backlog: cep-user-defined-ssp-declaration`（**尚未立项** ⇒ 立项后回填）。
> **⛔ 不回改头部该行**（append-only）—— 头部 `backlog:` 行**逐字保留**，实际指针以下表为准。

| # | change | 归档路径 | 承接本 ADR 的哪部分 |
|:--:|---|---|---|
| 1 | `cep-ssp-declaration` | `openspec/changes/archive/2026-11-26-cep-ssp-declaration/` | 决策 2（独立声明面 · `ssp.schema.json` + `ssps.json`）+ 决策 2.3（loader 形态/引用闭环）+ 决策 4（`RefKind::UserDefined`）+ V-24-2 逐格对账 |
| 2 | `cep-ssp-cp-q1b-landing` | `openspec/changes/archive/2026-11-27-cep-ssp-cp-q1b-landing/` | 决策 3.2 的**契约落点**（`family` 加第 4 值 `user-defined` + `protocol_version` 的 `user:<ssp-id>` 两分支）+ 决策 5 B2/B7 |
| 3 | `cep-ssp-batch2` | `openspec/changes/archive/2026-11-27-cep-ssp-batch2/` | 决策 6 交付终点（SSP → 装配 → 实验 4 件套）+ 决策 6.1（洞命中失败语义）+ 决策 6.2（掩码格两形态 · V-24-2 TileLink 形态）|

**边界**：本则只是把头部占位替换为可追踪指针。**决策 6 交付终点**的达成度与**表述纪律**（⛔ 不得说「协议语义已真实链路验证」· 零时序 ⇒ S2/`ADR-CEP-25`）以各 change 的验收报告与台账为准，⛔ 不由本则断言。

---

## Status Update（2026-11-27 · 第五则）—— SSP 声明面的**两个载体纳入 M1 冻结集**（决策）

> **性质**：末尾追加 SU（append-only）。⛔ 不改 §1~§9 与前四则 · ⛔ 新增 invariant 编号 = **0** · ⛔ 不改决策 1~7 的任何结论（本则**扩的是保护面**，不是能力边界）。
> **触发**：台账 **Entry #557 ⑥** 的 architect 域待裁项 —— 批 2 的 ⑨ 扩展了 `ssp.schema.json` 的掩码格形状，但实测该件与 `ssps.json` **均不在 M1 冻结集** ⇒ 声明面的契约形状可被**静默改写**。
> **审查**：`.rddf/reviews/cep-ssp-freeze-scope-ruling.md`（oracle → critic，顺序不可颠倒）。

### ① 事实底稿（实测 · 逐 `file:line` 核实）

| # | 事实 | 锚点 |
|:--:|---|---|
| 1 | 两件**均不在**冻结集：`FROZEN_GLOBS` 逐条枚举了 `protocol_instance.schema.json` / `fabric.schema.json` / `fabric.json`，**无** `ssp.schema.json` / `ssps.json` | `scripts/test/cep_freeze_check.sh:56` / `:57` / `:65`；manifest `artifact_count = 98`（`--update` 口径）|
| 2 | `ssps.json` **被多条闸内容级消费**（⛔ 不止「存在性」）：① 装配闸的 SSP 绑定维（`<ssp-id>` 必须在声明面**已登记** · 唯一真源）② 解释器按**事件名**匹配 ③ V-24-2 逐格对账 ④ 数据面判据组（anchor ⊆ 14 锚 / 原子性 / 「无等价」占比）| `include/tlm/cep/instance_assembly_gate.hh:238-240` · `include/tlm/cep/ssp_interpreter.hh:61` · `scripts/test/cep_ssp_check.sh:89-104`（D-2 / D-3 / A-9）|
| 3 | `ssps.json` 的路径是**编译期常量**（⛔ 不可配置）⇒ 用户自定义协议只有一个登记面 | `include/tlm/cep/instance_assembly_loader.hh:38`（`kDefaultSspsPath`）|
| 4 | ⭐ **`ssp.schema.json` 的语义消费者 = 0**：loader 的 E1~E14 是**手写校验**，⛔ 不读 schema；`cep_ssp_check.sh` 的 D-1 只判「JSON 与 schema **成对存在**」，不校验两者一致 | `include/tlm/cep/ssp_loader.hh:5-20`（E1~E14 逐条）· `scripts/test/cep_ssp_check.sh:87` |
| 5 | ⭐ **V-24-2 的覆盖 = 2 个内置 SSP**（`mesif_ssp` ↔ `kTable` · `tilelink_cap_ssp` ↔ `kTransitions`）；**第三个及以后的 SSP 无手写孪生件 ⇒ 无逐格对照面** | `test/test_cep_ssp_declaration.cc:3` / `:87` · `test/test_cep_ssp_runtime.cc:111` |
| 6 | ⭐ **既有对照面存在「事件名」盲区（范围已收窄）**：V-24-2 的 **TileLink 形态比对事件名**（`test/test_cep_ssp_runtime.cc:126-129`），**MESIF 形态不比对**（`test/test_cep_ssp_declaration.cc:98` 只断 `events.size()`，其后按索引逐格比内容）⇒ 对 `mesif_ssp` 把某事件**静默改名**，现有**全部**闸仍绿，而解释器按名匹配 ⇒ 行为静默漂移。`cep_ssp_check.sh` 的 A-6 只钉 14 个**锚名**、不钉逐协议事件名。⇒ **盲区 = 索引形态孪生件（MESIF）+ 全部无孪生件 SSP**（⛔ 不是「全部孪生件」）| `test/test_cep_ssp_runtime.cc:126-129`（比事件名）· `test/test_cep_ssp_declaration.cc:98` / `:111-135` · `scripts/test/cep_ssp_check.sh:10`（A-6 仅锚名）· `include/tlm/cep/ssp_interpreter.hh:61`（按名）|

⚠️ **事实 4 / 5 / 6 决定本裁决的形态**：两件的**防护缺口不同型** —— `ssps.json` 是「有闸内容级消费、但闸只对照**有孪生件**的协议、**且事件名比对只覆盖 TileLink 形态**」；`ssp.schema.json` 是「**零语义消费**、漂移完全不可见」。因此裁决须**逐件给理由**，⛔ 不得用一句「两件都属声明面」打包。

### ② 裁决

**纳入两者**（逐条枚举，与 `protocol_instance.schema.json` / `fabric.schema.json` / `fabric.json` 同型）。⛔ **不加**开放 glob（如 `include/tlm/cep/*.json`）—— 那会把**未裁决**的件一并拖入冻结面。

| 件 | 裁决 | 理由（对应 ① 的哪条事实）|
|---|---|---|
| `include/tlm/cep/ssps.json` | **纳入 M1** | 事实 2/3/5/6：它是用户协议绑定与解释的**唯一登记真源**；对「无手写孪生件」的 SSP，**冻结面是其唯一机器守护**（V-24-2 结构上不可能覆盖它们）；即便对**有**孪生件的协议，事件名重命名也在**部分形态**的盲区内（MESIF 形态不比对事件名 · 事实 6）⇒ 冻结补的正是这块 |
| `include/tlm/cep/ssp.schema.json` | **纳入 M1** | 事实 4：它是**用户读得到的契约声明**（决策 2 明文「JSON + 同名 `.schema.json`」），而它与 loader E1~E14 的一致性**无任何闸** ⇒ 单方面改写它 = 对用户宣告一个 loader 不执行的形状（或反之）⇒ 契约面的**双向不诚实**，只能由授权闸兜住 |

**⛔ 本则不做的三件**（⛔ 不得读成「已排除永久」）：

1. **不把 6 份 `*_state_spec.hh` 纳入冻结** —— 那是 §8 **F3**（迁移议题）的判权，冻结 6 份 ~900 行手写表会把授权链成本乘 6 而不改善守护（它们本身不是 verdict 的对照真源，只是被对照方）。
2. **不新增 `schema ↔ loader E1~E14` 的一致性闸** —— 事实 4 的**根因**（两套手写定义）需要新闸才能闭合；本则只把「改它要授权」机器化，⛔ **不宣称**「一致性已被保证」。该闸登记为后续项（见 ③ 后续项清单 ①）。
3. **不改 `artifact_count` 与冻结清单本身** —— 本则只裁「纳入」；实际入集是一次**独立五步链**（见 ⑤ 落点）。

### ③ 选项对比

| 案 | 结论 | 理由 / 代价 |
|---|---|---|
| **A. 两者都纳入**（本则）| ✅ **采纳** | 覆盖事实 5 的结构性盲区（无孪生件 SSP）+ 事实 4 的零消费面。代价 = 新增 SSP 与声明面演进各走一次授权（成本可计量：1 台账 Entry + 1 `--update` + 2 commit + 1 复验）|
| B. 只纳入 `ssps.json` | ❌ 否决 | 数据被冻结而**形状**自由 ⇒ 可把 `ssp.schema.json` 改成与 loader 不符的形状，用户按 schema 写声明在 loader 侧必红（或反向：schema 收窄而 loader 仍接受旧形态）⇒ 契约面的**引用闭环**被破坏，且无闸可见 |
| C. 两者都不纳入（靠 V-24-2 + 合同测试）| ❌ 否决 | V-24-2 的覆盖面由**手写孪生件数量**决定（事实 5）⇒ 新增 SSP 天然零覆盖；合同测试确会读 `ssps.json`（`test_cep_ssp_contract.cc:45-52`），但 C1 只断言**属性级**不变量（逐事件 `flow` ∈ 10 流 / `anchor` 可解析 · `:62-85`），⛔ 不断言**内容同一性** ⇒ 保持 flow/anchor 合法的事件改名照样绿；且它⛔ 不读 `ssp.schema.json` ⇒ 「有测试」不等于「有守护」|
| D. 纳入 + 同批加 schema↔loader 一致性闸 | ⚠️ **部分采纳** | 方向正确，但闸的判据形态（E1~E14 逐条 ↔ schema 逐键的映射、红因码对齐）本身是一个需要独立设计与反向 fixture 的决策 ⇒ ⛔ 不塞进本裁决（避免「裁决 + 实现」混在一篇），登记为后续项；映射输入底表见 **附录 A** |

**登记为后续项（⛔ 本则不实施、也不预设结论）**：① `schema ↔ loader E1~E14` 一致性闸（案 D 的闸，判据输入 = 附录 A）；② 同目录四个**实例面装配件**（`protocol_instances.json` / `collective_planes.json` / `perm_upgrades.json` / `sources.json` + 两份 schema）的冻结集 membership（判据口径见 ④ ⓪ 边际条款）；③ 事件名对照面（事实 6 的盲区）是否值得加闸。三项若立项，走 §8 F 表追加，⛔ 不在本则暗设。

### ④ 后果 / 代价

**正面**

- 无手写孪生件的 SSP 首次获得**机器守护**（冻结面是结构上唯一可行的手段）。
- 声明面形状的演进进入**可审计通道**：谁改、为什么改、授权在哪，都有 provenance。

**负面**

- 新增一个 SSP 需要一次五步链（`--update --authorized-by`）⇒ 协议扩面的**边际成本上升**。⚠️ 这是**有意**的：若新增协议不需要任何审阅，则「声明面是契约」这句话不成立。
- **非对称**：`mesif_ssp` 是 `mesif_state_spec.hh` 的手工转写，而 `.hh` **不在**冻结集 ⇒ 一次「`.hh` 改表 + 数据跟随」会变成「`.hh` 自由改 + 数据走授权」的混合形态。**接受**该非对称：方向是安全的（贵的是被保护的 verdict 对照面，不是 `.hh`）；若反过来冻结 `.hh` 则属 F3。
- **摩擦的具体形态（⛔ 提前写明，免得被当缺陷报）**：`cep_freeze_check.sh` 已注册 ctest（`test/CMakeLists.txt` 的 CEP 闸族）⇒ SSP 设计**迭代中途**本地跑全量 ctest 会红。⇒ 开发节奏 = **分支内自由迭代、收口时一次性授权**（与既有冻结件同型，⛔ 不是本则引入的新负担）；判据与注册点：`test/CMakeLists.txt:884-886`。

**⓪ 边际条款（本则不无限推广）**

本则的判词是「**协议面登记件**（罕见、语义扩展、且是无孪生件 SSP 的唯一守护）⇒ 纳入」。⛔ **不**推广到「**实例面装配件**」—— 同目录下 `protocol_instances.json` / `collective_planes.json` / `perm_upgrades.json` / `sources.json`（及其 schema）虽同样被装配闸内容级消费，但它们是**例行实验操作**的数据（每加一个实验就改），冻结它们会给每次实验加授权闸，对**例行操作**的收益不抵成本。⇒ 二者按**变更频率 + 语义扩展性**区分，⛔ 不按「是否被闸消费」区分。该四个件是否入集 = **独立后续裁决项**（与 ③ 的一致性闸同列，见该段后续项清单 ②）。

**风险**

- ① **一致性仍无闸**（事实 4）：冻结只保证「改动需授权」，⛔ **不保证**「改动后 schema 与 loader 相符」。⇒ 授权签批时须**人工核对** —— 核对表见 **附录 A**（E1~E14 逐条 ↔ schema 锚点 ↔ 覆盖/未覆盖）；长期解 = 新增一致性闸（本则 ③ 案 D）。
- ② 冻结后 `artifact_count` 由 98 → **100** ⇒ 若清单未同步 `--update`，无参复验**必红**（这是预期的失败态，⛔ 不是缺陷）。
- ③ **冻结保护的是文件，不是「唯一登记面」这个角色**：`ssps.json` 的路径住在**未冻结**的 `include/tlm/cep/instance_assembly_loader.hh:38`（`kDefaultSspsPath` 编译期常量）⇒ 若把它改写指向另一个文件，被冻的 `ssps.json` 成死件，而 V-24-2 硬编码读旧路径（`test/test_cep_ssp_declaration.cc:29`）**照样绿**。⚠️ 该绕行通道**先于本裁决存在**，且冻结面机制在原理上管不到代码侧（`fabric.json` 同构）⇒ 本则**不宣称**「声明面唯一真源性质已受保护」，只宣称「静默数据漂移的成本提高」。

### ⑤ Verification（前瞻判据 · 可勾选 —— ⛔ 不是已跑完的实测日志）

- [ ] **V-24-14** `cep_freeze_check.sh` 的 `FROZEN_GLOBS` 含 `include/tlm/cep/ssp.schema.json` 与 `include/tlm/cep/ssps.json` **两条逐字枚举**，且无参复验 `rc=0`。载体：`bash scripts/test/cep_freeze_check.sh`。
- [ ] **V-24-15** manifest 的 `artifact_count == len(artifacts)` 且两件在 `artifacts` 字典中各有一个 `"<path>": "<hex>"` 条目（该字典是 path→hex 映射，⛔ 无 `sha256` 键名）。载体：`python3 -c "import json;d=json.load(open('docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json'));print(d['artifact_count']==len(d['artifacts']), 'include/tlm/cep/ssp.schema.json' in d['artifacts'], 'include/tlm/cep/ssps.json' in d['artifacts'])"`（三项皆 True）。
- [ ] **V-24-16（反向 / 判别力）** 两件任一被改一字节而**未**走 `--update` ⇒ 无参复验**红**（⛔ 不得只靠正向存在性）。
- [ ] **V-24-17** 冻结清单未引入开放 glob（`include/tlm/cep/*.json` 一类）⇒ `FROZEN_GLOBS` 中该目录下**只有**逐条枚举的三件（`protocol_instance.schema.json` / `fabric.schema.json` / `fabric.json`）**加上**本则的两件（共 **5** 条，且均不含 glob 元字符）。载体：`grep -n "include/tlm/cep/" scripts/test/cep_freeze_check.sh`（命中集 = 5 条纯文件名）。

**实施落点（⛔ 本则不实施）**：一次独立五步链 —— ① 台账 Entry（授权，planner 写）② 产物 commit（`cep_freeze_check.sh` 加两行枚举）③ `--update --authorized-by "Entry #N"` ④ 清单单独 commit ⑤ 无参复验 `rc=0`（per `docs/guide/cep-usage.md` §12.6）。

### ⑥ 边界

- ⛔ **不改**决策 1~7（尤其决策 2 的「独立面」定性、决策 2.2 的三项性质、决策 6.2 的过渡期真源定位）；
- ⛔ **不改** §6 既有 V-24-1 ~ V-24-13（本则只**新增** V-24-14~17）；
- ⛔ **不宣称**「SSP 声明面已受 M1 保护」—— 本则只是裁决，**未实施**；在该五步链完成前，⑨ 的 contract 面**仍**可被静默改写（表述纪律同「⛔ 不把"已裁"说成"已落地"」）。
- ⛔ **不宣称**「唯一真源性质已受保护」—— 冻结管文件不管代码侧指向（④ 风险③）。
- ✅ 本则使 §8 **不新增 F 项**（F1~F5 不变）；③ 的三项后续项若立项，应走 §8 F 表追加，⛔ 不在本则暗设。

### 附录 A —— `E1`~`E14` ↔ `ssp.schema.json` 覆盖表（授权签批核对用 · 一致性闸的**输入**底表）

> **读法**：✅ = schema 已表达该子规则；❌ = **loader-only**（schema 未表达 ⇒ 只改 schema 无法使该规则失效，但**也**无法使它与 loader 对齐）。⚠️ 一行可含多个子规则，逐子规则判。锚点 = `include/tlm/cep/ssp.schema.json`（132 行）。
> ⚠️ **本表是核对手册，⛔ 不是判据** —— 它**不**取代一致性闸；它存在的理由是「冻结后授权签批必须人工核对」（④ 风险①）。

| 红因码 | 子规则 | schema | 锚点 |
|:--:|---|:--:|---|
| `E1` | `schema` 字面量 == `cep-ssp-declaration/v1` | ✅ | `:10`（`const`）|
| `E2` | `ssp.id` 形态 `^[a-z][a-z0-9_]*$` | ✅ | `:75`（`pattern`）|
| `E2` | `ssp.id` **重复** | ❌ | 无 `uniqueItems`（仅 `states` 有）|
| `E3` | `states` 空 | ✅ | `:80`（`minItems: 1`）|
| `E3` | `states` 重名 | ✅ | `:81`（`uniqueItems`）|
| `E4` | `events` 空 | ✅ | `:86`（`minItems: 1`）|
| `E4` | `events` 重名 | ❌ | 无 `uniqueItems` |
| `E5` | `transition` 维度 == `states × events` | ❌ | 仅 `type` 约束（`:89-96`），维度靠 loader |
| `E6` | 目标 ∉ `states` 且 ≠ `null` | ❌ | 仅 `type: [string, null, object]` |
| `E7` | `anchor` ∉ **14 核心锚** | ✅ | `:28-33`（`enum`）|
| `E7` | 无 `anchor` ⇒ 须 `flow` + `architect_approval` 同时在场 | ✅ | `:50-51`（`if/then` + `required`）|
| `E7` | `architect_approval` **非空** | ❌ | 仅 `required`，无 `minLength` |
| `E8` | `flow` ∉ canonical **10 流** | ✅ | `:38-41`（`enum`）|
| `E9` | `perm` ∉ `{none,read,unique,writeback}` | ✅ | `:111`（`enum`）|
| `E10` | `basis_kind` ∉ 4 值 | ✅ | `:58`（`enum`）|
| `E10` | `basis_projection_kind` ∉ 4 值 | ✅ | `:123`（`enum`）|
| `E11` | `basis_kind` / `basis_pending` 维度 == `states × events` | ❌ | 仅 `type: array` |
| `E12` | `basis_projection_*` 维度 == `states` | ❌ | 仅 `type: array` |
| `E13` | `transition` **全为空洞**（退化 SSP）| ❌ | 无（结构性判据，schema 不可表达）|
| `E14` | 掩码格**形状**（缺 `target_mask` / 多余键 / 非整数 / 负）| ✅ | `:95-105`（`required` + `additionalProperties:false` + `minimum: 0`）|
| `E14` | 掩码**位宽** > `states` 数 | ❌ | 依赖 `states` 长度（跨字段，draft-07 不可直表）|

**汇总**：21 条子规则中 **12 条** schema 已表达（✅）· **9 条** loader-only（❌）⇒ ⛔ **不得**把 `ssp.schema.json` 读作 loader 的等价物（本表即为「不」的证据）。

**关联**：台账 **Entry #557 ⑥**（待裁项）· 实施五步链的 Entry（**待 planner 落**）· `docs/guide/cep-usage.md` §12.6（五步授权链）· 先例 `Entry #56 B1'`（`fabric.json` 入集：**被闸消费 ⇒ 静默改它翻转 verdict**）· `Entry #324 C-2′`（glob 全量 + 显式排除表口径）

---

## Status Update（2026-11-27 · 第六则）—— **决策 4 的落点**（路径 A）+ **V-24-7 判据重锚** + **决策 2.3 的 SSP 面口径澄清** + ④⓪ 逐件精确化

> **性质**：末尾追加 SU（append-only）。⛔ 不改 §1~§9 与前五则 · ⛔ 新增 invariant 编号 = **0** · ⛔ 不改决策 1~7 的**结论**（本则填的是决策 4 的**实施前置**：载体落点）。
> **触发**：用户裁决「**走路径 A**」+ 核查发现 —— 决策 4 的载体（`RefKind` 第 4 档 + `sources.json`）**全仓未实施**，而 ADR 自己的 **V-24-7 判据状态仍是「待落地」**。
> **审查**：`.rddf/reviews/cep-refkind-userdefined-ruling.md`（裁决）+ `.rddf/reviews/cep-ssp-taxonomy-test-audit-oracle.md`（oracle 1 轮 · `APPROVE` · 4 处执行前必改已全落）· 台账 **Entry #562**（授权载体）

### ① 决策 4 的**落点**已定（⛔ 不改决策 4 的结论，只定载体）

**问题**：决策 4 逐字要求「须**显式声明**『本声明为用户自定义』（⛔ 不得隐式落 `RepoDerived`）」，但**未指定载体落点** ⇒ 实施阶段该义务悬空。

**裁定（三候选逐一排除后取 ③）**：

| 候选 | 裁定 | 理由 |
|---|---|---|
| ① 实例面 `family = user-defined` | ❌ 不足以单独承担 | 它确实显式声明了「用户自定义」（协议级诚实性成立），但只在**实例面**；决策 4 要治的是**逐格 `basis` 的来源伪装**，且手写载体是**协议内**的（让它感知实例属性 = **层次倒置**）|
| ② `sources.json` 登记一条 `user_defined` 条目 | ❌ 语义不通 | `sources.json` 的条目 = **外部来源**（规范条款 / 论文 / 仓内锚点）⇒ 用户自创协议**无外部来源** ⇒ **无条目可登记**（第 4 档是「**来源类型**」，不是「来源条目」）|
| ③ **SSP 声明面加协议级字段 `source`**（值域恰 `user_defined`）| ✅ **采纳** | SSP 声明面**就是**「用户协议的自描述面」⇒ 「本协议出处 = 用户自创」在此自述最自然；⛔ 不与 4 个手写载体耦合；⛔ 不扩实例面 14 属性（决策 2 的冻结面）|

**配套实施面（A1~A6）**：① `RefKind` 增第 4 档 `UserDefined = 3`（⛔ 不计入 `Direct` / `B3b`）② 新增 `resolve_explicit(id, declared_user_defined)` 三条语义（未登记+声明 ⇒ `UserDefined`；未登记+未声明 ⇒ **仍** `RepoDerived`；已登记 ⇒ 仍登记档）③ `ssp.schema.json` 的 `ssp` 增可选 `source` ④ loader 新红因 **E15**（值域外）⑤ `kind_name` 补 case ⑥ 两 spec 文本 3 档 → 4 档。
**配套一致性闸**：装配闸第 ⑧ 维 **`[IAG-10]`** —— 实例 `family == user-defined` ⇒ 其 SSP **必须**自述 `source: user_defined`。⚠️ 不做本维 ⇒ 保证链在「**未声明** `source` 的用户协议」侧**留口**（实例声明 user-defined、声明面却无可判出处 ⇒ 仍退回隐式 `RepoDerived`）。

### ② ⭐ **V-24-7 判据重锚**（⛔ 不只翻状态 —— 原判据在路径 A 下**不可用**）

**原判据**（§6，逐字）：「**来源登记**：`UserDefined` 档未登记 id ⇒ **fail-closed**；`ref` 可空但其余四字段必填」+「移除一个 `UserDefined` id ⇒ 必红；`note` 置空 ⇒ 必红」。其**载体列**写的是「`source_registry.hh` 第 4 档 + `sources.json` + 载体自足白名单」。

**为何不可原样沿用**：路径 A 下**不新增** `sources.json` 条目（无外部来源可登记）、SSP 面**无** `note` 字段（批① D-3）⇒ 原判据的**触发面在实现形态里不存在** ⇒ 照原样「勾上」= 用一个不可触发的判据冒充已验收。

**⇒ 自本则起，V-24-7 以如下文本为准**：

> **V-24-7（重锚）** —— 第 4 档的**三条**机器判据：
> ① **`resolve_explicit` 的三条语义**：未登记 + 显式声明 ⇒ `UserDefined` + `registered=false`（⛔ 不得隐式 `RepoDerived`）· 未登记 + 未声明 ⇒ **仍** `RepoDerived` + `registered=false`（既有 fail-closed **零失效**）· 已登记 ⇒ 仍按登记的档（逐格可挂既有三档）。载体：`test/test_cep_source_registry.cc` 的 **SRK-07**。
> ② **`source` 值域**：值域外 ⇒ **`E15`** 红；缺省 = 「有外部来源」（⛔ 不许「省略即用户自定义」）。载体：`ssp_loader.hh` 的 E15 + `test_cep_ssp_runtime.cc` 的 E15 用例。
> ③ **声明 × 实例一致**：移除**被实例引用**的 user SSP id ⇒ **`[IAG-09]`** 红；实例 `family == user-defined` 但其 SSP 未自述 `source: user_defined` ⇒ **`[IAG-10]`** 红。载体：`test/test_cep_instance_assembly.cc` 的 IAG-09/IAG-10 用例。
> ⚠️ **保留**：`UserDefined` ⛔ 不计入 `Direct` · ⛔ 不计入 `B3b`（决策 4 原文，本则不改）。
> ⚠️ **前向守卫**：「声明 `user_defined` 却带非空 `basis.ref` ⇒ 红」**不实现** —— SSP 面**无** `basis.ref` 字段（批① D-3 + `additionalProperties: false`）⇒ 该规则**永不可达** ⇒ 写了即**死代码**。将来引入 `ref` 字段时须补（已在 loader 注释与 §1 登记）。

### ③ **决策 2.3 的 SSP 面口径澄清**（与正文的**字面**不一致，⛔ 不改正文）

**事实**：决策 2.3（`:101`）逐字把 loader 校验深度写成「形态 + **引用闭环**（状态 / 事件 / **`Basis.ref` id** / perm 值 / flow 引用均在允许集内）」；但批① design **D-3** 显式收窄 ⇒ SSP 面**不表达** `basis.ref` / `basis.note`，且 `ssp.schema.json` 的 `additionalProperties: false` ⇒ **SSP 面连 `ref` 字段都不存在** ⇒ `ssp_loader.hh` 的 E1~E16 **无一校验 `ref`**。

**⇒ 自本则起，决策 2.3 的「引用闭环」在 **SSP 面**读作**四项**：状态 / 事件 / `perm` 值 / `flow` 引用（⛔ **不含** `Basis.ref`）。⚠️ 该澄清**只**针对 SSP 声明面；4 个**手写载体**的 `basis_ref_kind_consistent()` 义务（含 `ref` 解析）**逐字不变**。

### ④ SU 第五则 ④⓪「边际条款」的**逐件精确化**（append-only ⇒ 追加，⛔ 不改前则正文）

前则把 4 份实例面数据件统称为「例行实验操作的数据（每加一个实验就改）」⇒ **实测不精确**（它们是**声明注册表**）⇒ 判据改为**三条按序**：

1. **自带 / 所属 ADR 的冻结口径优先**（⛔ 不得越过）；
2. 其次 **Entry #56 B1'**（内容级消费 ⇒ 静默改它翻转 verdict）；
3. 最后**频率**（仅对 `protocol_instances.json` 成立 —— 其 `status` 随**每个协议实现落地**翻转）。

**逐件结果（台账 Entry #562 · `.rddf/reviews/cep-instance-plane-freeze-membership-ruling.md`）**：`sources.json` **入集**（B1' 成立）· `protocol_instances.json` **不冻**（频率成立）· `collective_planes.json` + schema **不冻**（自带**冻结前置未满足**：`registered_regions` 无实例归属键）· `perm_upgrades.json` + schema **不冻**（**`ADR-CEP-12` SU 2026-11-26 决策 ① 逐字「诞生即不冻结」**）。
⚠️ **本条同时纠正本会话此前 2 处判断**：SU 第五则 ③ 的后继批（Entry #561）曾把 `collective_planes.schema.json` / `perm_upgrades.schema.json` **冻结**；后者的口径与已签批决策**直接冲突**、前者**前置未满足** ⇒ 已由 Entry #562 **移出**（C-1b 声明行）。**过程教训**：判 membership 时除查「谁消费它」，还须查「**它自己（或其所属 ADR）声明了什么冻结口径**」—— 口径藏在 JSON 的 `derived_from.freeze_state` / `authority_note` **字段值里**（易漏读）。

### ⑤ 边界

- ⛔ 不改决策 1~7 的结论（本则只填**载体落点**与**判据文本**）；
- ⛔ 不新增 invariant 编号；⛔ 不扩实例面 14 属性；⛔ 不改 `sources.json` 内容（⛔ 不新增条目）；
- ⛔ **不宣称**「决策 4 已完整落地」：**逐格 `basis.ref`** 仍不在 SSP 面（决策 2.3 的口径澄清已明示）⇒ 「用户协议的**逐格**来源登记」在 SSP 面**不存在**，本则只保证「**协议级**出处自述 + 三条机器判据」。

**关联**：`.rddf/reviews/cep-refkind-userdefined-ruling.md` · `.rddf/reviews/cep-ssp-taxonomy-test-audit.md`（D-1 ~ D-7）· `.rddf/reviews/cep-instance-plane-freeze-membership-ruling.md` · `.rddf/reviews/cep-ssp-taxonomy-test-audit-oracle.md` · 台账 **Entry #562** · `ADR-CEP-12` SU 2026-11-26 决策 ① · `CP-Q-1a`（事件词表 · 私有事件事实）
## Status Update（2026-11-28 · 第七则）—— **V-24-14 / V-24-15 / V-24-17 的锚点重锚**（SSP 声明面**迁到目录形态**）

> **性质**：末尾追加 SU（append-only）。⛔ **§1 ~ §9 正文与前六则 SU 逐字未变**；⛔ **新增 invariant 数 = 0**；⛔ **不改决策 1~7 的任何结论**；⛔ **不改 §6 V-24-1 ~ V-24-13**。
> **本则性质**：**指针迁移**（per change `cep-ssp-config-surface` · 台账 **Entry #566** · 用户裁决 2026-11-28「视作指针迁移 ⇒ 走 append-only SU，不重裁决策」）。
> **上游**：architect 裁决 `SYN-D1`（v2 · `.rddf/reviews/cep-ssp-pipeline-rulings.md` §①）· objective `obj-cep-ssp-driven-pipeline` §4.3 · metis 1 轮（23 条处置见 `.rddf/improvements/cep-ssp-config-surface.md`「metis 结论」段）。

### ① 为什么需要本则（**旧锚点已永久不可满足**）

§6 ⑤ 的 **V-24-14 / V-24-15 / V-24-17** 三条**逐字**锚定「`include/tlm/cep/ssps.json` 是**两件逐字枚举**之一」：

- V-24-14 —— `FROZEN_GLOBS` 含 `include/tlm/cep/ssp.schema.json` 与 `include/tlm/cep/ssps.json` **两条逐字枚举**；
- V-24-15 —— manifest 的 `artifacts` 含 `include/tlm/cep/ssps.json` 一个 `"<path>": "<hex>"` 条目；
- V-24-17 —— `FROZEN_GLOBS` 中 `include/tlm/cep/` 下**只有**逐条枚举（且共 **5** 条，均不含 glob 元字符）。

⇒ SSP 声明面迁到**目录形态**（`cep.ssps` 指向目录 ⇒ 扫 `configs/cep/{std,user}/*.json` 并合并）后：
**旧单件 `include/tlm/cep/ssps.json` 被物理删除**（⛔ 不留双真源），三条判据**逐字**不再可能满足 ⇒ 若不重锚，它们将**永久红** ⇒ 等价于把 ADR 的判据面废掉。

### ② 重锚后的判据（**决策不变 · 只换载体**）

| 原判据 | 重锚后 | 变更性质 |
|---|---|---|
| **V-24-14** | `FROZEN_GLOBS` 含 `include/tlm/cep/ssp.schema.json` **一条逐字枚举** + `configs/cep/std/*.json` **一条字面 glob**（⛔ 不用 `configs/cep/**` ⇒ `user/` **免授权**、不在冻结面） | 载体迁移（枚举 → 目录 glob）|
| **V-24-15** | manifest 的 `artifacts` 含 `include/tlm/cep/ssp.schema.json` 与 `configs/cep/std/` 下**每一件**的 `"<path>": "<hex>"` 条目（⛔ `include/tlm/cep/ssps.json` **不再在册**） | 载体迁移 |
| **V-24-16**（反向 / 判别力）| **不变**（任一冻结件被改一字节而未走 `--update` ⇒ 无参复验红）| ⛔ 未变 |
| **V-24-17** | `FROZEN_GLOBS` 中 `include/tlm/cep/` 下**只有** `protocol_instance.schema.json` / `fabric.schema.json` / `fabric.json` / `ssp.schema.json` **四条逐条枚举**（⛔ 仍**无**开放 glob `include/tlm/cep/*.json`）；**另**新增 `configs/cep/std/*.json` 一条**字面 glob**（⛔ 非 `**`）⇒ 冻结面**总数 = 5 条**（`include/tlm/cep/` 下 4 + 目录 glob 1），**glob 元字符只出现在该目录 glob 一条** | 载体迁移（**「不引入开放 glob」的性质保持**）|

⭐ **新增的「该 glob 必须非空」断言**（per `SYN-D1` v2 · 冻结边界）：`configs/cep/std/*.json` 的展开匹配数 **== 0** ⇒ 冻结闸报红（签名 `FROZEN_GLOB_EMPTY`）—— 否则「空匹配」会**静默冻结 0 件** ⇒ 迁移后比现状**退化**（现状单件承载 2 个内置 SSP）。⚠️ **显式白名单**：仅此一条 glob 必须非空；⛔ **不做**「所有 glob 必须非空」（会误伤条件性 glob）。

### ③ 决策面（⛔ 一律未改）

- ⛔ 决策 2 的「**独立面**」定性**未改** —— 声明面仍**独立于**实例声明面（`protocol_instances.json` 的 ArchForge 派生副本链**未动**）。
- ⛔ 决策 2.2 的三项性质**未改**；决策 3.x / 4 / 6 / 7 **未改**。
- ⛔ §8 F5 的五项**未改**（本则只换**冻结载体**）。
- ⛔ 决策 4 的 `RefKind::UserDefined` 第 4 档与 `[IAG-10]` 第 ⑧ 维**未改**（`user/` 面的 `source: user_defined` 逐**条目**判定由本仓实现，⛔ 不改 ADR 口径）。

### ④ 边界（⛔ 防误读）

- ⛔ 本则**不宣称**「声明面唯一真源性质已受保护」—— 仍受 §8 ⑤ ④ 风险③ 的**代码侧指向**通道限制（冻结管文件不管代码侧指向）。
- ⛔ 本则**不宣称**「`schema ↔ loader E1~E16` 一致性已有闸」—— 仍是 §8 ⑤ ① 的**未覆盖项**（本次**未新增**该闸）。
- ⛔ 本则**不改** §6 V-24-1 ~ V-24-13（尤其 V-24-2 的**逐格对账**语义**未变** —— 对账对象由「旧单件里的 `mesif_ssp`」改为「`configs/cep/std/mesif_ssp.json` 里的 `mesif_ssp`」，**对账面本身逐字未变**）。

**关联**：change `cep-ssp-config-surface`（`openspec/changes/cep-ssp-config-surface/`）· 台账 **Entry #566**（含 C-1b 移出声明行）· `.rddf/reviews/cep-ssp-pipeline-rulings.md` §①（`SYN-D1` v2）· `.rddf/improvements/cep-ssp-config-surface.md` · `ADR-CEP-12` SU 2026-11-26 决策 ① · `docs/adr/ADR-CEP-00-platform-charter-and-governance.md` 决策 1

## Status Update（2026-11-30 · 第八则）—— **L2 不蕴含 L3**（生产接线）⇒ 「可执行」由 L1 + L2 即已满足；+ `SYN-D2` 的**效力范围**登记

> **性质**：末尾追加 SU（append-only）。⛔ 不改 §1~§9 与前七则 · ⛔ 不改 §6 的 V-24-1 ~ V-24-17 · ⛔ 新增 invariant 编号 = **0**。本则只做**一件**事（裁 L3 的判权），并**登记**两类上游事实（② 与 ③ 均为登记，⛔ 非新决策）。
> **触发**：objective `obj-cep-ssp-driven-pipeline` 三个 change 归档后复核发现 —— `SspDrivenProtocolEngine` 仍**零生产接线**（`set_ssp_tables()` 的生产调用方 = 0 · `ssp_event_maps.json` 的 `maps: {}` ⇒ 实测 `ready() == false`），而**子项 1.2**（「要的是**可执行**语义面」）可被援引为「运行期消费已被要求」。
> **审查**：`.rddf/reviews/cep-ssp-runtime-consumption-ruling.md`。

### ① 决策：L3 **蕴含** L2、但 L2 **不**蕴含 L3 ⇒ 「可执行」由 L1 + L2 即已满足

三落点按**两条正交轴**定义（轴 A = 「机制是否可运行」· 轴 B = 「生产配置是否接线」）：

| # | 落点 | 判据（可判定） | 现状 |
|---|---|---|---|
| **L1** | **生成期**静态洞检（与 A / B 两轴**无关**：不涉及运行期机制） | 对声明面跑 `ssp_interpreter` ⇒ 全格洞检 | ✅ 已实现（`cep-ssp-e2e-demo`） |
| **L2** | **机制可运行**（轴 A 正 · 轴 B **未要求**） | 注入 `set_ssp_tables(ssp_doc, event_map, ssp_id)` 后 `ready() == true` **且** dispatch 发生 | ✅ 已实现且被测试覆盖（`ssp_driven_protocol_engine.hh` · `test/test_cep_ssp_driven_engine.cc`） |
| **L3** | **生产接线**（轴 A 正 **且** 轴 B 正：仿真期该实例的行为真源 = 注入的数据面） | **`set_ssp_tables()` 的生产调用方 ≠ 0** **且** 仿真中该实例经数据面驱动 | ⚠️ **无**（生产调用方 = 0 ⇒ 判据第二半「仿真中该实例经数据面驱动」**不可满足**） |

**蕴含关系（逐条，⛔ 不混用「互斥」与「正交」）**：
- **L3 ⟹ L2** —— L3 是 L2 的**加强**（在「机制可运行」之外**额外**要求生产接线）。⚠️ 二者**不是**互斥关系；
- **L2 ⇏ L3** —— 机制可运行（测试注入即可成立）不要求任何生产接线；
- **L1 与 L2 / L3 相互独立** —— 生成期洞检不涉及运行期机制。

**裁定**：子项 1.2 的「可执行语义面」由 **L1 + L2** 满足（「**执行**该数据面的稳定态语义」在注入 + dispatch 面成立；子项 6.1 的前提措辞亦为「**从声明面升级到执行面后**」）⇒ **⛔ L2 ⇏ L3，「可执行」不蕴含 L3**。
⇒ 以此为由推进 L3 的路径**不成立**；L3 的作用域**另行裁决**（见 ③ 的 F6）。
⚠️ 本裁定的**判别力上限 = 措辞 + 评审**（无机器载体 ⇒ 沿 `V-18-1` 的同源性质，⛔ 不宣称已机器化）。

### ② 登记（⛔ 非新决策）：`SYN-D2` 的三段分工 + `event_map` 落点，其**效力范围 = objective**

`SYN-D2`（`.rddf/reviews/cep-ssp-pipeline-rulings.md`）已裁：**状态迁移面** = ✅ SSP 数据驱动 · **入站事件映射** = ⚠️ 声明驱动但**必须显式**（`event_map`，⛔ 不可由锚表推导）· **出站响应策略** = ❌ 协议中立固定策略；`event_map` 的落点 = **独立 born-unfrozen 声明源 `include/tlm/cep/ssp_event_maps.json`**（⛔ 不落 `protocol_instances.json` · ⛔ 不落模板的 `protocol_slots`）。

**该裁定的效力范围 = `obj-cep-ssp-driven-pipeline` 的 objective 面（E2E 最小骨架内）** —— 其范围限定句逐字在 `.rddf/reviews/cep-ssp-pipeline-rulings.md:125`（「**本 objective** 的『通用引擎』= 在 E2E 最小骨架内可用」）；objective 正文 `.rddf/roadmap/objectives/obj-cep-ssp-driven-pipeline.md:41` 是其改写句（「本 objective 的实际形态是『一个通用引擎 + SSP 数据驱动』」），⛔ 两处不可互相顶替引用。
⇒ **本则只登记该事实**（使 ADR 面可检索到「该裁定存在、住在哪个文件、范围多大」），⛔ **不把它升格为 ADR 级边界**（升格须另走 ADR 修订；本则不做，也⛔ 不得被读作已升格）。

### ③ 本则**不裁**的三项（§8 外追加项 · 登记性质 · ⛔ 本则不对其表态）

⚠️ 编号 **F6 / F7** 是**本则自用的未决项标签**，⛔ **未写入 §8 的 F 表**（§8 正文现为 F1~F5，⛔ 正文不改）⇒ 若将来立项，须按 SU 第五则 ③ 的既定纪律走 **§8 F 表追加**，⛔ 不得以本则的编号视为已入表。

- **F6 · L3 的作用域与其护栏（两项均未裁）** —— ① **作用域未裁**：是否扩到 user-defined 生产路径 / 既有 6 协议。② **若采纳 L3 则需回答的候选问题**（⛔ 以下是**问题清单**，不是要求清单）：三条静默路径（未注入 / 整条 flow 未声明 / 空事件序列）是否须与洞命中**可区分** · 违例码族是否须区分「载荷越界 / 形态错误 / 洞命中」且归口明确 · `可判性 × 档位` 是否须为两正交轴。问题底稿见审稿报告。
- **F7 · 决策 6.2 对**无手写孪生件**的 SSP 的收敛判据不可满足（登记）** —— 6.2 要求「逐格相等」，而 SU 第五则 **①（事实底稿 #5，`:417`）** 已实测 **V-24-2 的覆盖 = 2 个内置 SSP**（`mesif_ssp` ↔ `kTable` · `tilelink_cap_ssp` ↔ `kTransitions`），**第三个及以后的 SSP 无手写孪生件 ⇒ 无对照面** ⇒ 该判据对本 ADR 服务的 user-defined 类**永不成立**（除拿解释器与自身比 = 循环）。⛔ 本则**不改 6.2**（改即重锚判据，须单独裁）；仅登记为未决项。
- **F1 的追加面（登记，不计新编号）** —— `hop_timing_capabilities.hh` 对本引擎路径的覆盖空缺：**J-1** 绑 `protocol_instances.json` 的 `id` 集，而本引擎是 **`params` 选型、不在实例表** ⇒ 覆盖不到；**J-5** 的编译期否定断言（`test/test_cep_hop_timing_capabilities.cc:57-75`）只覆盖 **5 / 7** 个 `*_protocol_engine.hh` 类型 ⇒ 未覆盖 **2 个**：本引擎 **与 `CohifProtocolEngine`**（后者为**既有**缺口，⛔ 不属本则范围，仅如实并列）。（J-4 按 `*_protocol_engine.hh` 文件名匹配，**能**覆盖 ⇒ 不在此列。）⇒ 归入 **§8 F1（`ADR-CEP-25`）** 的起草必答面。

### ④ 边界

- ⛔ 不改决策 1~7 的结论；⛔ 不改 §6 的 V-24-1 ~ V-24-17；⛔ 新增 invariant 编号 = 0；⛔ 不扩实例面 14 属性；⛔ 不改 §8 的 F1~F5；
- ⛔ **不裁 L3 作用域**（F6）；⛔ **不改 6.2**（F7）；⛔ 不宣称任何 L3 实现已存在；
- ⚠️ **决策 6 交付终点（「能被装配、能被实验」）与 L3 的关系，本则不断言** —— 「装配 + 实验」是否等同 L3、当前是否已达，以 F6 的裁决与各 change 的验收为准；⛔ 不得据本则 ① 反推「L3 已被要求」，也⛔ 不得据决策 6 反推「L3 已被满足」；
- ⛔ **档位不变** —— 本则不构成 `ADR-CEP-20` 决策 6 的升档依据（**档 2 的载体**是协议级引擎，但档 2 的**证据**仍需「不变量观测面」，另裁）。

**关联**：`SYN-D2`（`.rddf/reviews/cep-ssp-pipeline-rulings.md`）· `ADR-CEP-20` 决策 6（档位阶梯 + 跨档聚合禁令）· `ADR-CEP-06`（F6 ② 的 owner ADR —— 该归属**由本文 `:101`「由实验侧违例闸承担（`ADR-CEP-06`）」推导**，⛔ 非本则新裁；挂 SU 的触发随 F6 立项）· §8 **F1**（③ 第三项归入）· objective `obj-cep-ssp-driven-pipeline`（用户裁决 ③「SSP 走生成期驱动 + 生成期洞检，⛔ **不在运行期接 `set_ssp_tables`**」= L3 当前未被采纳的实证）· `.rddf/reviews/cep-ssp-runtime-consumption-ruling.md`。

## Status Update（2026-11-30 · 第九则）—— F6② 三条护栏 ⇒ **L3 生产接线的三条准入条件**（无静默路径 / 违例码族 + 归口 / `可判性 × 档位` 两正交轴）

> **性质**：末尾追加 SU（append-only）。⛔ 不改 §1~§9 与前八则 · ⛔ 不改 §6 的 `V-24-1`~`V-24-13` 与第五则的 `V-24-14`~`V-24-17` · ⛔ 新增 invariant 编号 = **0** · 本则只**新增** `V-24-18`~`V-24-20`（沿第五则的先例：判据写在 SU 的 Verification 段，⛔ 不回写 §6）。
> **触发**：`ADR-CEP-24` SU 第八则 ③ 的 **F6 ②**（问题清单）—— 用户已裁 F6 ① 作用域 = **(b)**（台账 Entry **#572**）⇒ ② 的候选问题**成为必答项**；另 `ADR-CEP-06` SU#13 **明文委派**「三条静默路径**是否也计 `undecidable`**、是否必须计数」给 F6 ②（`:1152`）。
> **审查**：`.rddf/reviews/cep-24-l3-admission-conditions-ruling.md`（oracle → critic 的处置与遗留归属）。

### ① 决策：L3 生产接线在满足**三条准入条件**前 ⛔ 不得声明达成

**效力面**：第八则 ① 的 **L3 判据**（生产调用方 ≠ 0 且仿真中经数据面驱动）是**达成声明**；本则为其追加**三条准入条件** —— 三条**机制**（分族计数 / 逐类可分 / 上抛路径）任一**未具备** ⇒ **不得**声明该实例「经数据面驱动」，⚠️ 此为**机制级**前置，与 AC-1 表的**逐 run 归属**（如 `:231` ⇒ **该 run** 计 `undecidable`）**分两层**：前者约束「能不能声明 L3」，后者约束「某次 run 产不产结论」，⛔ 且**不得**以 **L1 / L2 /「装配 + 实验」**替代 L3 的声明（承重依据 = `:647`「L2 ⇏ L3」+ `ADR-CEP-06` SU#13 `:1153` 注③ / `:1173`「以 F6② 为准」；Entry #572 ⑤ ④ 降为**旁证**）。

**现状**：`set_ssp_tables()` 的生产调用方 = **0** · `ssp_event_maps.json` 的 `maps: {}` ⇒ 三条准入条件**尚未具备**；本则**不宣称**任何 L3 实现已存在。

#### AC-1 · 无静默路径 · 无无据断言：四类出口**逐类定性**，处置各异

| 出口（`include/tlm/cep/ssp_driven_protocol_engine.hh`）| 事实（可核）| 定性 | 准入要求 | `undecidable` 归属 |
|---|---|---|---|---|
| `:229` `if (!ready_) return;` | 注入期 fail-closed（`set_ssp_tables()` 失败 ⇒ `ready_ == false`，`:71` / `:102`；默认亦 `false`）⇒ 运行期被触达 = **调用方绕过注入闸** | **接线错误**（非协议缺陷）| 数据层**逐类可分**（可观测、⛔ 不得与洞命中同形）；⛔ **不计入协议违例族** | **不计**（run 未接入 ⇒ 无实验结论可言） |
| `:231` `if (!flows.contains(flow)) return;` | loader **只校验已声明的 flow**（`ssp_event_map_loader.hh:177-197` 遍历 `it.value()`；`is_event_map_flow()` 仅用于**拒绝非法 flow** `:65-72` / `:180-183`）⇒ **无「5 条流齐备」检查**；`ssp_event_maps.json` 的 `_note` 明写「无 flow 声明 ⇒ 无键集约束，合法」⇒ **可达** | **声明面事实**（整条 flow 未声明）—— 不是缺陷，是「该 flow 的事件未被声明」这一事实 | 数据层逐类可分；⛔ **不得判红**（合法声明会误红）；⛔ 不计协议违例族 | **计**（该 flow 的事件未被声明 ⇒ 该 run 对该 flow **无结论**） |
| `:245` `if (seq.empty()) return;` | loader 允许**单键**空数组（`value_ok` 空数组合法）且只拒「整 flow 全空」（`ssp_event_map_loader.hh:223-225`）⇒ **可达且合法** | **声明的合法 no-op** | 数据层逐类可分；⛔ **不计违例**；⛔ 不改状态 | **不计**（声明明确「无事件」⇒ 结论仍成立） |
| `:167` `out.coherent = true;`（`on_address_resolve`）| 引擎**无条件**写 `coherent = true`；而基类 `NullProtocolEngine<N>`（`include/tlm/cep/protocol_engine_base.hh:563` / `:633-642`）的「**最小诚实语义**」恰是「**不做任何一致性声称**（`coherent = false`）」（`:640`）⇒ **无声明依据的一致性断言**；⚠️ **全仓孤例**：全仓 **9 处** `on_address_resolve` override 中 **8 处**为 `false` —— **5 处**显式写 `false`（`protocol_engine_base.hh:640` · `mesif_protocol_engine.hh:618` · `chi_rnf_protocol_engine.hh:496` · `test/cep_test_protocol_engine.hh:43` · `test/test_cep_chstream_bidirectional_macro.cc:57`）、**3 处**保持 `AddressResolveResult` 的**默认** `false`（`protocol_engine_base.hh:148`；moesi_gpu / tilelink / ualink 三个引擎），**仅** SSP 引擎 `:167` 置 `true`；⚠️ 现有测试 `test/test_cep_ssp_driven_engine.cc:268` 调了它但**未断言** `out.coherent` / `out.home_node` | **无据断言**（不是「不动作」，是断言了模型未提供的东西）—— 比三条静默出口更危险 | 数据层逐类可分；⛔ **不得无条件为真**（无声明依据时按**全仓既有口径**置 `false` —— `protocol_engine_base.hh:640` / `mesif_protocol_engine.hh:618` / `chi_rnf_protocol_engine.hh:496`；⛔ **不新造**「一致性依据」声明维度） | **计**（无据的一致性断言 ⇒ 该 run 的一致性结论不成立） |

⇒ **共同要求**：四类出口**在数据层逐类可分**（各自可观测、⛔ 不得合并为同一「无动作」、⛔ **不得与洞命中同形**）。⚠️ **码族命名与计数器命名归实施批**（本则只钉「逐类可分」这一义务）。

#### AC-2 · 违例码族 + 归口：运行期**唯一可达族 = 洞命中**，其余归「内部不一致」

现状：`violations_` **单计数器混计**三个分支（`:235` / `:250` / `:253`）。**静态核对**（逐条）：

| 分支 | 成因 | 引擎路径下是否可达 | 归属 |
|---|---|---|---|
| `:253`（`r.violation_count`）| **洞命中**（转移落在 `0xFF` 洞 / 空集 / 空掩码，`ssp_interpreter.hh:169-176`）| **可达** | **运行期违例族**（唯一）—— ⚠️ 但须**排除**引擎侧地址近似诱发的洞命中（§③ 的 `completion_addr()` 近似）：该子集**归「引擎近似」**，⛔ 不计入声明面族、⛔ 其 `undecidable` ⛔ 不得读作「声明面缺陷」 |
| `:235`（`!cell.contains(key)`）| 键域越界 | **不可达** —— loader 强制「键集 == 载荷域全组合」（`ssp_event_map_loader.hh:187-197`）+ 引擎键派生（`:187-220`）与 `payload_keys()`（`:75-91`）**逐域相等** | **内部不一致**（命中即**判红** = 实现缺陷）⛔ 不得记协议违例、⛔ 不得沿用 `:234` 注释的**成因标签**（「载荷越界」与实际成因 —— 键派生 ≠ 载荷域 —— 不符；⚠️ 该注释的**前提**「注入期已保证键集完备」与本则核对结论**一致**） |
| `:250`（`!r.ok`）| 形态错误（`ssp_interpreter.hh:88-91` SSP 未登记 / `:109-112` 起始态未声明 / `:125-129` 事件未声明）| **不可达**（引擎 `:88-95` 已钉 `ssp_id` 已登记 + `init_state_ = states[0]`；`state_` 只写入解释器产出的**已声明**目标态 `:256-258` + `ssp_interpreter.hh:153`；事件名已由 loader `[SSPENG-03]` 校验 `ssp_event_map_loader.hh:209-211`；**单目标形态**的转移目标由 loader **E6** 保证为**已声明 state**（`include/tlm/cep/ssp_loader.hh:216-217`）⇒ 三条成因逐一被前置排除 | **内部不一致**（命中即**判红**）。⚠️ 该形态在**绕过 loader 直调解释器**时**可达**（`ssp_interpreter.hh:58-62`「入参前置条件」自陈：emit 测试等调用方**可绕过** loader）⇒ 但那**不是引擎路径** |

**裁定**：
- **族必须分**（混计 ⇒ 不同成因不可定位修复路径 ⇒ 与 `ADR-CEP-06` SU#13 §② 要消灭的「同形」病同源）；但**族数 = 1** —— 唯一可达族 = **洞命中**；`:235` / `:250` 归**内部不一致**分支 ⇒ ⛔ **不得**为不可达分支配族计数（否则造恒 0 的死指标）。
- **唯一归口 = 声明面**（运行期不兜底修复、不猜语义）—— 与决策 2.3（loader ⛔ 不承诺语义）+ `ADR-CEP-24:101`（语义缺口由实验侧违例闸承担）一致。
- **洞命中族必须上抛判定面**（该次实验 `judgeability == "undecidable"`，per `ADR-CEP-06` SU#13）—— ⚠️ 该上抛是**搬运既有比特**（解释器已有 `judgeable`，`ssp_interpreter.hh:53` / `:172`），⛔ **不是新造信号**；真实缺口 = **引擎丢弃了 `r.judgeable`**（`ssp_driven_protocol_engine.hh:248-259` 从未读它）+ **生产 sink 两个键都没写**。
- **计数须可机读**（分族计数或带码计数），⛔ 不得只有单一 `violations()` 总量。

#### AC-3 · `可判性 × 档位` = **两条正交轴**

- **判定：是，两条独立轴**（档位 = 证据强度上限，`ADR-CEP-20` 决策 6 的 0/1/2；可判性 = 该 run 能否产结论，`ADR-CEP-06` SU#13 的 `judgeability`）⇒ ⛔ **不得由单一取值承载两维**。
- **推论 1**：`undecidable` ⇒ **任何**档位下该 run **无一致性结论**（`ADR-CEP-06` SU#13 §⑤ 的单向蕴含，在本则登记为 L3 准入条件）。
- **推论 2**：`undecidable` **不是降档** ⇒ ⛔ 不得表达成「更低档位」/「弱证据档」；⛔ 不得因档位高而读成 `pass`。
- **推论 3（收窄）**：⛔ **不得因** `undecidable` 而**免除已存在的**档位声明义务 —— ⚠️ `undecidable` 的 run **不作任何一致性断言**（per `ADR-CEP-20:143`「档 0 的 0 永远空洞 ⇒ 拓扑级 run 不能作为任何一致性安全断言的证据」+ `ADR-CEP-06` SU#13 §⑤）⇒ 决策 6(i) 的前提「**任何一致性断言**必须声明其档位与载体」**不触发** ⇒ 本则**不扩权**到「无结论时也必须声明档位」，只钉「既有的档位声明不得因无结论而被抹掉」。
- **载体边界**：⛔ 本则**不新造 tier 字段载体**（归 `ADR-CEP-20` 的 backlog `cep-evidence-tier-declaration`，**未立项**）⇒ 本则只钉「两轴不得合成」+「`undecidable` 不降档」+「既有档位声明不免除」。

### ② 登记：F6 ② 的候选问题**已逐条回答**（⛔ 非 §8 F 表条目）

| F6 ② 的候选问题（第八则 ③ 原文）+ `ADR-CEP-06:1152` 的委派 | 本则回答 |
|---|---|
| 三条静默路径是否须与洞命中**可区分** | **是** —— AC-1（逐类定性 + 处置各异；⚠️ AC-1 已扩为**四类** —— 三条静默出口 + 一条无据一致性断言） |
| 违例码族是否须区分「载荷越界 / 形态错误 / 洞命中」且**归口明确** | **是，但族划分须修正** —— AC-2：「载荷越界」与「形态错误」在**引擎路径**下**均不可达**（静态核对）⇒ 运行期唯一可达族 = **洞命中**（+ 2 条内部不一致分支）；唯一归口 = 声明面 |
| `可判性 × 档位` 是否须为**两正交轴** | **是** —— AC-3 |
| **（`ADR-CEP-06:1152` 明文委派）** 三条静默路径**是否也计 `undecidable`** / 是否必须计数 | **已答** —— AC-1 表的「`undecidable` 归属」列：`:229` **不计** · `:231` **计** · `:245` **不计**（另：`:167` 无据一致性断言 **计**）；「是否必须计数」= **必须**（数据层逐类可分）。⚠️ `:231` / `:167` 计 `undecidable` **不适用** `ADR-CEP-06:1152` 的等式 `ssp_violations > 0 ∧ ssp_judgeable != true`（该等式**仅**适用于**洞命中**原因）⇒ 实施方 ⛔ 不得据此断言 |

⇒ **F6 ② 闭合**（⛔ **不写入 §8 的 F 表** —— §8 F 表是**未决议题**表（每行 = 触发条件 / 阻塞 + 归属 = 另立 / 立项）⇒ **已闭合项不是 F 表条目**；第八则 ③ 的「若将来**立项**，须按 SU 第五则 ③ 走 §8 F 表追加」针对的是**立项**动作，不是**闭合**登记；且 F6 / F7 是该则自用标签）。
⚠️ **F6 ①**（作用域）= **(b)**（用户裁决 · 台账 Entry **#572** · objective §4.5）⇒ 与本则合看，**F6 两项均已答**；⚠️ **硬门解除的登记归台账 Entry**（⛔ 本则不代记）。
⚠️ **F7 不受本则影响**（决策 6.2 对无手写孪生件的 SSP 不可满足，仍挂）。

### ③ 不在本则（逐条指明归属）

- **判定面取值语义**（`judgeability` 的值域 / 三态推导 / 追溯边界）—— `ADR-CEP-06` SU#13（⛔ 不重复裁）；
- **tier 字段载体** —— `ADR-CEP-20` 的 backlog `cep-evidence-tier-declaration`（**未立项**）；
- **模块类型形态**（哪个模块类型接受 `ssp_id` / `event_map_ref`）与 **`event_map` 逐条转写**（`E-3` / `E-4` 类 glue ⛔ 不可由锚表推导）—— planner 立项 → builder 实施；
- **`completion` 回调无地址的近似** —— 引擎取「首个已触达地址」或**地址 0**（`:223-225`）⇒ **登记为已知近似**（属「按地址」建模的固有近似）⛔ 本则不裁、⛔ 不得读作「已可判」；
- **「一致性依据」的声明形态**（若将来要让 `coherent = true` 有据可依）—— ⛔ 本则不裁；⛔ **不新造** SSP schema 的新维度（涉 `ssp.schema.json` 冻结件 ⇒ 另走五步链）；
- **实现**（分族计数 / 四类出口可分 / 判定面上抛 / 主 spec 与闸）—— **本则只钉义务，不实施**。

### ④ Verification（前瞻判据 · 可勾选 —— ⛔ 不是已跑完的实测日志）

- [ ] **V-24-18（AC-1 · 无静默路径 · 无无据断言）** 四类出口**在数据层逐类可分**（⛔ 不得合并、⛔ 不得与洞命中同形）：① `:229` 未注入 ⇒ 可观测，**不计**协议违例族、**不计** `undecidable`；② `:231` 整条 flow 未声明 ⇒ 可观测，**计** `undecidable`，⛔ **不得判红**（合法声明会误红）、⛔ 不计协议违例族；③ `:245` 空事件序列 ⇒ 可观测，**不计**违例族、**不计** `undecidable`；④ `:167` 无据 `coherent = true` ⇒ **代码面 / 静态判据**：⛔ 不得出现**无条件**的 `coherent = true`（若保留则须有声明依据；该依据形态 ⛔ 本则不裁 ⇒ **当前形态下等价于置 `false`**）⇒ ⚠️ **反向 fixture 无**（修正后不可复现）⇒ ⛔ **禁当鉴别力判据**（沿 `ADR-CEP-20` V-20-1 / V-20-2 标注形态）。载体：`include/tlm/cep/ssp_driven_protocol_engine.hh` + `test/test_cep_ssp_driven_engine.cc`（反向 fixture：①②③ 各注入一次 ⇒ 逐类可分）。归因：**无**（守门判据，沿 `V-24-8` / `V-24-11` 先例）。
- [ ] **V-24-19（AC-2 · 族 + 归口）** ① 运行期违例**分族可分**：唯一可达族 = **洞命中**（`violations_` 不再混计）；`:235` / `:250` **命中即判红**（实现缺陷 ⇒ ⛔ 不得记协议违例；⛔ **不得**为其分配运行期族计数或 metric 计数器 —— 如需可观测，用断言 / 诊断字段）；② 洞命中 ⇒ 该次实验 `judgeability == "undecidable"`（**搬运**解释器既有 `judgeable` 比特；判定面取值语义归 `ADR-CEP-06` SU#13）；③ 产出侧：含 SSP 判别子的产物**必须**有 `judgeability`（缺失 ⇒ 判红）—— 承接 `ADR-CEP-06:1150` / `:1198` 的**已钉活义务**。载体：`include/tlm/cep/ssp_driven_protocol_engine.hh` · `include/tlm/cep/e2e_metrics.hh`（`cep_e2e` 生产 sink · `:187` 注册 · 当前**未写**四键任一）· `test/test_cep_ssp_driven_engine.cc` · `test/test_cep_ssp_experiment_emit.cc:127-130`（当前唯一 SSP 产出方）· **待落地**：`tools/render_report.py` 的三态读取 + `experimental/metrics.schema.json` 的 `judgeability` 属性（进 `properties` 不进 `required`，per `ADR-CEP-06:1209`）。归因：**无**。
- [ ] **V-24-20（AC-3 · 两正交轴）** ① ⛔ 本则**不重复裁**值域（归 `ADR-CEP-06` SU#13 `:1146`）；本则只钉「**两轴不得合成**」—— `judgeability` ⛔ 不得承载档位语义；② `undecidable` 的 run ⛔ 不得被标为任何档位的「通过」，⛔ 不得表达成降档；③ ⛔ **不得因** `undecidable` 而**免除已存在的**档位声明义务。⚠️ ②③ 为**文档层**（per `ADR-CEP-20:148` —— 档位声明义务 = **新增的人工纪律**，**无独立机器闸**）⇒ 人工评审；反向 fixture **无** ⇒ ⛔ **禁当鉴别力判据**。载体：`ADR-CEP-20` 决策 6(i) 声明面 + `ADR-CEP-06` SU#13 §⑤。归因：**无**。

⚠️ **本则不宣称三条已具备**：当前**无**从引擎到判定面的上抛路径（引擎**丢弃了** `r.judgeable` · 生产 sink **未写** `judgeability`）⇒ 三条均属**实施阶段义务**；实施时的载体落点（主 spec / `tools/render_report.py` / `experimental/metrics.schema.json` 均在冻结面）走五步链。

### ⑤ 后果 / 代价（登记面）

① **实现成本抬高**：三条准入条件使 L3 的达成门槛 = 分族计数 + 四类出口逐类可分 + 判定面上抛 + 产出侧 `judgeability` 写入 ⇒ **实现量显著大于**「把引擎接上生产」。
② **行为面**：AC-1 第 4 类要求改 `ssp_driven_protocol_engine.hh:167`；既有测试 `test/test_cep_ssp_driven_engine.cc:268` **隐含依赖**当前取值（未断言 `out.coherent`）⇒ 改动有**行为面**，实施批须先补基线断言再改。
③ **「命中即判红」的处置形态未定**：`:235` / `:250` 在生产路径上是 assert 还是诊断字段 ⇒ ⛔ 本则**不裁**（实施批选；⛔ 不得因此推迟准入条件生效）。
④ **既有 run 的判定面影响面**：`:231` 计 `undecidable` ⇒ 含未声明 flow 的 run，其判定面由 ⚪/✓ 变为 **⚪ + `undecidable` 标识**（⛔ 不追溯既有产物，per `ADR-CEP-06` SU#13 的不追溯纪律）。

### ⑥ 边界

- ⛔ 不改决策 1~7；⛔ 不改 §6 的 `V-24-1`~`V-24-13` 与第五则的 `V-24-14`~`V-24-17`；⛔ 不新增 invariant id；⛔ 不改 §8 的 F1~F5；⛔ **不写 §8 的 F 表**；
- ⛔ **不改 6.2**（F7 仍挂）；⛔ 不改 `ADR-CEP-20` 决策 6（档位表与声明义务的适用范围均未扩权）；⛔ 不改 `ADR-CEP-06` SU#13；
- ⛔ **不宣称任何 L3 实现已存在**（生产调用方仍 = 0）；⛔ 不宣称三条准入条件已具备；
- ⛔ **不代记台账** —— objective `obj-cep-ssp-driven-pipeline` §4.5 ⑤ 的**硬门 = ④ 的 item 1 / 2 两项架构裁决均落地**：本则闭合 **item 1**，`ADR-CEP-06` SU#13（台账 Entry **#573**）已闭合 **item 2** ⇒ 两项架构裁决至此**均落地**（**硬门解除的登记归台账 Entry**，⛔ 本则不代记）；**item 3 = planner 立项**（实施本体）⇒ ⛔ 本则**不预判**其形态与排期。

**关联**：第八则（F6 ② 的问题清单 · L1/L2/L3 判据 · `:647`）· 台账 Entry **#572**（F6 ① 作用域 = (b)）· `ADR-CEP-06` SU#13（判定面「不可判」取值 · `judgeability` · `:1152` 委派）· `ADR-CEP-20` 决策 6（档位阶梯 + 声明义务 · `:143` / `:148`）· `ADR-CEP-24:101`（语义缺口归实验侧违例闸）· `:140`（决策 6.1 洞命中 = 违例计数 + 不可判）· `:226`（V-24-11）· `include/tlm/cep/ssp_driven_protocol_engine.hh:161-168,223-225,228-260` · `include/tlm/cep/ssp_event_map_loader.hh:65-72,75-91,177-197,209-211,223-225` · `include/tlm/cep/ssp_interpreter.hh:53,147-148,169-176` · `include/tlm/cep/protocol_engine_base.hh:633-642` · `test/test_cep_ssp_driven_engine.cc` · objective §4.5 ④⑤ · `.rddf/reviews/cep-24-l3-admission-conditions-ruling.md`。
