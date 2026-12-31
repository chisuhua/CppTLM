# ADR-X.22: TlmUnit 装配面契约（端口注册时机 / 装配后接线 / 连接引用分层）

## Status

2026-12-04 · 双审完成，问题项全闭 · 待立项 · **2026-12-14 user 裁决 Accept**（V22 判据 24/24 已回填 · F-14 载体义务已履行 · v22-closeout 已归档合并 · 验收报告已补齐）⇒ 决策生效；已知残留（R7 部分闭合 / 门槛口径漂移）见 `## Status Update` 2026-12-14 条 — Accepted

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: `ADR-X.21`（TlmUnit 外部 Packet 平面契约 · Proposed）。本 ADR **只补** X.21 未覆盖的两面（端口注册时机与装配后接线 / 连接引用分层与端点判定），⛔ **不重裁** X.21 的 D1~D8。
- **关联 change**: `backlog: cpptlm-tlm-unit-json-assembly`（待 planner 立项；本文为其前置，⛔ 不含实施）。
- **AC 映射**: V22-1~V22-23 为前瞻判据；立项后回填 change AC 编号。**已回填（2026-12-08）**：V22-19 ← `cpptlm-tlm-unit-subtopology` AC-10；**V22-19b ← `cpptlm-tlm-unit-directional-cycle-detection` AC-1 / AC-4 / AC-5 / AC-8 / AC-12**（方向维度）。**已回填（2026-12-11）**：其余判据的 **change AC 映射以 `.rddf/reviews/ADR-X.22.md` §2 逐条证据表为准**（判据 → 证据命令 → 等级 → 限定）；其中 V22-7 ← `cpptlm-tlm-unit-assembly-v22-closeout` AC-3（本次新增专测 + 变异 M1）、V22-14 ← 同 change AC-4（本次新增正向专测 + 变异 M2/M3）、V22-10 / V22-21 / V22-2 **未勾**（理由见 `## Status Update` 2026-12-11 条）。
- **审稿报告**: `.rddf/reviews/ADR-X.22.md`（oracle → critic；审查者只读，由 architect 誊写）。
- **前置依赖**: `ADR-X.21` 的 **D2 change**（`TlmUnitPacketPort` 落地）。在此之前 V22-1/V22-2/V22-3/V22-12 是**前瞻判据、不可执行**（见 D6）。

---

## Context（背景与问题）

### 事实基础（读码实测，2026-12-04）

| # | 事实 | 位置 |
|:--:|---|---|
| F-1 | `instantiateAll` 步骤序：Step 2 建实例 → Step 4 `set_config` → **Step 4.5 `simulate_instantiate`（内嵌整个内层 `instantiateAll`，含内层 Step 6/7/9）** → Step 5/6 连接解析建 pair → Step 7 建 ChStream 端口并 mirror 进模块自身 `PortManager` → Step 7b/7c → Step 9 对每个本 factory 的 `module_instances` 调 `incorporate_parent(nullptr)` | `src/core/module_factory.cc:375-425, 481, 559-588, 711-788, 818-915, 1368-1620, 1634-1641` |
| F-2 | **Step 6 对 SimModule 自身 `PortManager` 端口不可达**：`module_instances` 命中后**只走 `findInternalPath`**、无 else 回退 ⇒ 非 exposed 时 `src_port=nullptr` ⇒ `[WARN] Source port not found` **静默丢弃整条连接** | `module_factory.cc:711-738, 742-767, 781-785` |
| F-3 | **`classify_endpoint` 现状完全无类型判定**：只有 `findInternalPath` → `getOutput/InputConfigs()` 非空 → 硬错误①；它是 **Step 7c** 的 exposed 分类器，不是主解析器 | `module_factory.cc:1400-1432` |
| F-4 | `mirrorExisting*` 只写 `label→map`，**不入 vector**、同名 **静默覆盖**（注释明写「不入 vector 是**有意设计**」：ChStream 端口由 adapter 驱动，避免 `tick` 碰空 VC）⇒ `topology_dumper` 遍历 vector，**看不见** mirror 端口 | `include/core/port_manager.hh:193-207`、`include/utils/topology_dumper.hh:58,165,208` |
| F-6/F-7 | ① `ModuleFactory` **从不调用** `init()`（仅 board/SoC 显式调用，基实现**无幂等守卫**）；② `incorporate_parent` 默认**递归**子 SimModule ⇒ 嵌套被调两次（内层 Step 9 传 `nullptr` + 外层递归传 `this`），`parent==nullptr` **无法区分**「本层 factory 顶层」与「全局顶层」 | `src/tlm/gpu/dgpu_board_shell.cc:175`、`src/abi/cpptlm_emulator.cc:169`、`include/core/sim_object.hh:99-101`、`include/core/sim_module.hh:225-231` |
| F-8 | `instantiateAll` **零** `add_child`/`set_parent` ⇒ JSON 装配**不建 parent 链** ⇒ `unitName()` 退化、层次 `reset()` 不递归 | `include/core/tlm_unit.hh:38-44`、`include/core/sim_object.hh:135-141, 199-213` |
| F-9 | `ChStreamModuleBase` 只有纯虚 `set_stream_adapter`，**无 getter**；adapter 归 factory 的 `stream_adapters_` | `include/core/chstream_module.hh:38`、`module_factory.cc:907` |
| F-10 | Step 7a 对 `ChStreamAdapterFactory` 未知类型 = `DPRINTF(ERROR)+continue` ⇒ **Release 静默**且 `instantiateAll` 仍返 true；0.3 预扫描只查类型注册表、**不查** adapter 工厂 | `module_factory.cc:821-825, 345-373` |
| F-11 | 所有失败早退都在 `instances = std::move(object_instances)` **之前** `return false`；`~ModuleFactory` 的清理只遍历**成员** `instances`（此时为空）；`ModuleGroup::clearAllGroups()` **只清 groups、不清 instance 登记表** | `module_factory.cc:163-1250, 127-136, 1643`、`include/utils/module_group.hh:50-52` |
| F-12 | **`set_config` 是条件调用**：仅当 module entry 含 `params` 键 **或** 类型在 `param_admission` 白名单内；否则**整段跳过** | `module_factory.cc:449-491`、`include/core/param_admission.hh:70-116` |
| F-13 | `ModuleFactory` **无宿主指针**（仅 `EventQueue* event_queue`）；`SimModule` ctor 自建 `internal_factory` ⇒ 内层 factory 不知道该 `add_child` 给谁 | `include/core/module_factory.hh:39-47`、`include/core/sim_module.hh:76-79` |
| F-14 | `ModuleGroup` 全局 instance 登记表：每层都 `registerInstance(name, obj)`（`[name]=obj` **覆盖**）；`unregisterInstance` 会 **`delete`** | `module_factory.cc:492-498`、`include/utils/module_group.hh:20-44` |
| F-15 | Step 9 迭代 `module_instances` 的 `SimModule*`；`add_child` **非拥有**且**不去重**；`~SimObject() = default` | `module_factory.cc:1634-1641`、`include/core/sim_object.hh:199-203` |
| F-16 | `simulate_instantiate` 仅当 cfg 内联非空 `modules` 时调 `internal_factory->instantiateAll` ⇒ **父自身不在内层 factory** ⇒ 父 inline `connections` 只能表达 child↔child | `include/core/sim_module.hh:127-150` |
| F-17 | `kCompositeOnly` 在**每层** Step 2 无条件拒 ⇒ 嵌套 `modules` 内同样被拒，无法表达「仅可嵌套」 | `module_factory.cc:395-408` |
| F-18 | **两组冻结头不同**：`ADR-DGPU-08` §2.4 的 4 头 **vs** `INV-CEP-07-IC5` 的 4 头（后者含 `include/tlm_legacy/pcie/pcie_endpoint_ip.hh`）+ ABI 头 | `test/test_cep_engine_and_numbering_contract.cc:219-233` |
| F-19 | PoC 判据对**全部注册类型名**做 `"poc"` 子串（大小写不敏感）断言 | `test/test_tlm_unit_poc_verification.cc:251-258` |

### 问题

X.21 裁决了「端点怎么解析、怎么失败、所有权怎么分」，**未裁决装配面本身**。四处留白：

1. **端口何时注册**。X.21 D7 定「类型级 C++ + `mirrorExisting*`」，未定时机。F-2 表明端口必须早于**任何** factory 的 Step 6；而 F-12 表明最自然的 `set_config()` 承载点**会随 JSON 是否写 `params` 而失效**。
2. **接线何时发生**。F-6（`init()` 在 JSON 路径不执行）、F-7（`incorporate_parent` 双调用 + 歧义 + `ADR-INC-01` 软失败）与 X.21 D3 的硬错误语义三条互斥。
3. **连接引用怎么分层**。F-2 + F-3 + F-16 共同导致 `module.label` 有三种可能语义，且现状会**静默丢弃**（F-2）或**误杀**（F-3 硬错误①）。
4. **既有缺口必须登记而非当成新引入**：F-8/F-9/F-10/F-11/F-13/F-14/F-17 各自独立。

---

## Decision（决策）

**单一决策：TlmUnit 壳的装配面契约。** D1~D8 是该决策的子条款（⛔ 不是八个独立决策）。

### D1 — 端口声明与注册时机

- 端口由**业务单元**（`TlmUnit` 派生类）以**类型级 C++ 声明**，用 `mirrorExisting*` 注册（X.21 D7 引用，本文不重裁）。⛔ 无 JSON 端口声明键（X.21 D1/D7 禁第二真源）；⛔ 不用 `add{Up,Down}streamPort`（会建第二对象 ⇒ 边界校验落空）。
- **注册时机 = 构造期**（唯一无条件执行的时机）。`set_config()` 仅可作**补充**，且必须幂等。
- **端口集依赖配置** ⇒ 该类型 **MUST** 进 `param_admission` 白名单，否则 F-12 会让 `set_config` 整段跳过。⛔ **不得**让「JSON 是否写 `params`」决定端口存在（这是 F-2 静默丢弃的翻版）。
- 漏注册的后果由 **X.21 D3**（TlmUnit 端点未解析 ⇒ 硬错误）兜底 ⇒ ⛔ 不在本 ADR 另造检测机制。
- 端口标识 = **非空、非纯数字**字符串标签；同标签多端口用 `label[i]`（X.21 D2 消歧）。基类 `TlmUnit` **不预置**固定端口集。

### D2 — 装配后钩子

- 新增 `virtual void on_assembled()`，声明在 **`TlmUnit`**（⛔ 不声明在 `SimModule`：F-15 的迭代集合是 9+ 个既有容器类，回归面差一个量级）。Step 9 对 `module_instances` 做 `dynamic_cast<TlmUnit*>` 过滤后**每层各调一次**。
- **per-level 语义**：只要求**本层 factory** 完成 ⇒ ⛔ 不需要「全局装配完成」信号，也不引入跨 factory 全局状态。
- **幂等**：同一壳被调 2 次 ⇒ pair 数 / `isBound()` / 计数均不变。F-15 的 `add_child` 不去重，故守卫必须有。
- **失败通道**：Step 9 **SHALL** `try/catch (const std::exception&)` ⇒ `return false` + stderr 含壳实例名与组件名（范式见 Step 4 `module_factory.cc:486-490`）。⛔ **异常不穿出**：`src/main.cpp:150-153` 无 catch，穿出即未定义展开（`factory` 栈对象析构可能被跳过）。
- **两种异常义务不混**：装配期由 `on_assembled()` 抛出的异常被吞并转装配失败；**运行期** `TlmUnitBoundaryError`（从 `send()` 抛出）**仍抛穿到调用方**，本条不改其语义。
- 钩子**不泛化接线**：`ShellInPort<BundleT>` 是 Bundle 类型级模板 ⇒ 基类只给**时序 + 不变量 + 失败语义**，具体接线是子类职责。
- ⛔ 不复用 `init()`（F-6）与 `incorporate_parent`（F-7 + `ADR-INC-01` 软失败 vs X.21 D3 硬错误）。

### D3 — 连接引用分层（四形态 + 两条禁令）

| 层 | 引用形态 | 语义 | 解析位置 |
|:--:|---|---|---|
| L1 | `module.label` | 该模块**自身**的端口 | 同层 Step 6（需补 fallback，F-2；**仅在端点类型判定为 TlmUnit 时启用**） |
| L2 | `parent.exposed_label` | 父命名空间引用**子**端口（X.15 / X.21 D7） | **单层**（shell→leaf）走 Step 6；**多层**（shell→shell→leaf）只能走 Step 7c，且受 X.15 D6② 单层限制 |
| L3 | 父 module entry 的 inline `connections` | 该父的**子命名空间内**，只覆盖 **child↔child**（F-16） | 内层 factory |
| L4 | `module.<纯数字>` | **Step 7b** ChStream 端口索引（既有语义） | Step 7b |

- **不可表达形态（显式登记）**：`parent.child.label`（跨层引用子的**自身**端口）**无法用现语法表达** —— `parsePortSpec` 只切第一个点（`module_factory.cc:139-145`），深度 2 的自身端口只能靠 exposed，而 exposed 必然解析到子的对象。⇒ 深度 2 的**自身端口**引用天然落在 D3b 的绑定冲突面上。
- **层数口径**：`TlmUnit` Packet 分支的层数由 **X.21 的 D2 change design** 定义（X.21 D7 末段已声明不承诺多层）⇒ 本 ADR ⛔ 不代裁层数。
- **禁令①**：同一条 link ⛔ 不得既出现在 L3、又出现在 L2 + 外层 `connections`（唯一真源）。
- **禁令②**：⛔ 不新增第二套连接键（X.21 D1）；⛔ L3 嵌套 **≠** 多层 exposed（X.15 D6② 不变）。
- **唯一性**：exposed external label **跨顶层模块全局唯一**；同模块内 exposed label 与自身端口标签**不得同名**。违例 ⇒ 装配期硬错误（`findInternalPath` 先命中先返回、无歧义检测，`sim_module.hh:199-210`）。

### D3b — 绑定来源可判定（D2 × D3 的衔接，补禁令①的检出能力）

- 壳 `on_assembled()` 已绑定的端口集合，与任何 exposed 路径可达的端口集合 **MUST 互斥**（否则内层 Step 9 先绑定 ⇒ 外层 7c 的 `isBound()` 守卫把**合法**拓扑判成硬错误）。
- ⛔ **不得**用 `isBound()` 单布尔承载禁令①：它不区分绑定来源（壳自接 vs 外层双写）⇒ 语义不足以判定「唯一真源」。
- 实施 MUST 二选一（ADR 不写函数名）：① 给 `SimplePort` 加**最小可诊断字段**（binder tag / peer 名）；② 约定「被 `on_assembled()` 绑定的端口 ⛔ 不得同时经 `outputs/inputs` 暴露」。⚠️ ① 只是补可诊断字段，**不加新禁令**。
- **不代裁层数**：孙层再暴露是否合法、层数上限 ⇒ 归 **X.21 的 D2 change design**（X.21 D7 末段明写「宿主允许再暴露孙层」+「层数由 D2 定义、本 ADR 不承诺多层」）⇒ 本 ADR 只裁「同一端口 ⛔ 不得既内接又外露」。
- 用户裁决「leaf↔leaf 一律经壳中转」落成**判定规则**：外层引用 `mid.pkt_in` 时，该端口 ⛔ 不得已被壳内接。

### D4 — 端点判定（作用域：**仅 TlmUnit 端点**）

- **现状订正**：`classify_endpoint` 目前**没有任何类型判定**（F-3）⇒ 本条是**引入**类型判定，⛔ 不是「改顺序」。
- 新顺序：**① 类型判定（TlmUnit 端点，X.21 D3）→ ② 自身 `PortManager` 标签 → ③ exposed 路径 → ④ 硬错误①**。
- **作用域限定**：新顺序**仅适用于被判定为 TlmUnit 端点的分支**；**非 TlmUnit 端点保持现状零变化**（X.21 D3 零回归）。⛔ 全局适用会翻转既有语义（见下条）。
- **理据独立**：X.21 D2 管的是「类型判定先于**后缀/索引解释**」（另一根轴）；本条管「类型判定先于**自身标签 vs exposed 路径**」。⛔ 不拿 X.21 D2 当授权。
- **登记行为翻转**：今日「声明过 exposed + 连接引用**它自己的** PortManager 标签」= 硬错误①（`module_factory.cc:1421-1428`）；改后 = 自身命中。该翻转**必须**逐条登记并全量回归既有 exposed 配置。
- **三个调用点的可见标签集不同**：mirror 端口在 Step 7a 才产生 ⇒ Step 5/6 时不可见、Step 7c 可见。⇒ ② 分支**只认** ctor/`set_config` 注册的标签；⛔ 把「判据唯一」误读成「三点结果恒等」。

### D5 — parent 链 / tick / reset

- JSON 装配**MUST** 建立 parent 链。归属 = **宿主 SimModule 经其 `internal_factory`**：新增 `ModuleFactory::set_host(SimObject*)`，由 `SimModule` 构造后设置（F-13 的落点；⛔ 不靠 `ModuleGroup` 全局表反查宿主 —— F-14 可被同名覆盖）。
- 挂点 = `ModuleFactory::instantiateAll` 内（Step 4.5 之后为子实例 `add_child`）。⛔ **不得**挂 `SimModule::simulate_instantiate`：9+ 类覆写会绕过，且 `pcie_endpoint_ip.hh` 属 `INV-CEP-07-IC5` 冻结头（F-18）。
- 所有权：`add_child` **非拥有** + `~SimObject()=default`（F-15）⇒ 无双删；**但必须幂等**（重复装配不得把同一 child push 两次）。
- tick：壳 `tick()` 驱动**内层 factory** 的 leaf；PoC 的自有 `children_` 覆写属**PoC 局部形态**，⛔ 不进生产契约。reset：层次递归覆盖 leaf。

### D6 — 实施对象边界与前序依赖

- 实施对象 = **新的生产 `TlmUnit` 派生类族**（进 `cpptlm_core`；壳注册 `ModuleFactory`，leaf 另需注册 `ChStreamAdapterFactory`）。⛔ PoC 类保持零注册 + 手工夹具（doc17 裁决 1 不变）。
- **命名约束**：新生产类型名 ⛔ **不得含 `poc` 子串**（否则 F-19 的现绿断言因命名失误变红）。
- **前序依赖**：本 ADR 的判据以 X.21 的 **D2 change**（`TlmUnitPacketPort` 存在）为前提 ⇒ 在其落地前，V22-1/V22-2/V22-3/V22-12 标注为**前瞻判据、不可执行**。
- `--list-types` 在生产语境**必然变化** ⇒ 与 PoC 的「逐行不变」是**不同语境**，⛔ 不得互相套用。现有闸只做「config type ⊆ registry」与「无 poc 子串」，新增类型不触发红。

### D7 — 环检测：per-layer 必做，跨层显式范围外

- **per-layer**：X.21 `## Status Update`（2026-12-04）登记的装配期环检测义务**必须覆盖每一层 factory 的出向图**（⛔ 不得默认「已被覆盖」而漏掉嵌套层）。
- **图模型口径**：出向图 = `connections[]` 建成的 `PortPair` 边（含 mirror 注册的 TlmUnit Packet 端口）；⛔ 不含 `on_assembled()` 内的代码级转发调用。
- **跨层环（声明为范围外）**：形如 `top → mid.exposed → mid 内 leaf → 出向 → top` 的环在**每层各自出向图**上都无环 ⇒ per-layer 检测**结构性漏检**。本 ADR 显式声明该形态**不在本契约面内**，理由：全局检测需要「装配完成」时点 + **端口枚举与 peer 访问能力**（`SimplePort::pair` 是 `protected`、无 `getPeer()`；mirror 端口不入 vector），两者都属新 core API，超出装配面契约。
- **归属**：跨层环检测归 X.21 的 D2 change design，若其不承担 ⇒ 立独立 backlog（附上述两项新 core 义务）；并按 `ADR-X.18` E-1（装配开放给用户自写 JSON ⇒ 深度守卫 **SHALL** 独立立项重议）并置登记。
- **过渡纪律**：跨层环检测落地前，**嵌套壳 + 跨层回边**的组合 ❌ 禁用。执行层级 = **文档级禁令**（本 ADR 不含实施；实施 change 须显式选择「机判拒绝」或「文档级并登记」，⛔ 不得默认已有机判）。

### D8 — PoC `attach_*` 的退役时点（承载「倾向移除」裁决）

- PoC 的唯一接线机制是 `attach_leaf` + `ChStreamLink`（`include/poc/poc_unit.hh:88-127,239-246`），且 PoC 不经 JSON 装配。
- 退役时点 = **生产装配路径可替代其全部接线能力之后**。在此之前 `attach_*` 与 `PocTopology` 夹具**并存保留**。
- ⛔ 不在本 change 移除 `attach_*`：那会连带摘掉 X.20/X.21 的既有判据（V17-*）。

### 已知缺口与实施义务（登记，不进 Decision 主条）

| # | 缺口 | 归属 |
|:--:|---|---|
| B-1/B-2 | ① mirror 端口不入 vector ⇒ `topology_dumper` 看不到 TlmUnit Packet 连接（F-4）。**是有意设计**（避免 tick 碰空 VC）⇒ ⛔ 不得把 mirror 塞进 vector（会崩）；本 change 只义务「限定 X.21 F-10『可视化零改动可见』的适用范围」。② `getOwner()==nullptr` 时 dumper 的 `side_b->getOwner()->getName()` 有空指针风险 ⇒ 本 change 修 | 本 change + X.21 Status Update |
| B-3 | leaf 类型未注册 `ChStreamAdapterFactory` ⇒ Release 静默且仍返 true（F-10）⇒ 装配期**必须硬错误** | 本 change |
| B-4 | 失败路径在 `ModuleGroup` 全局 instance 表留悬垂裸指针，`unregisterInstance` 会 `delete` 它（double-free 面）（F-11/F-14）⇒ **本 change 只做「失败时撤销本层 `registerInstance`」**（`ModuleGroup::eraseInstance` 已存在），全量修复归本项 | 本 change（部分）+ 独立 backlog（全量） |
| B-5/B-8 | ① `~ModuleFactory` 调**全局** `clearAllGroups()` ⇒ 嵌套 factory 析构抹掉外层 group 定义（F-11）；② `kCompositeOnly` 每层无条件拒（F-17）⇒ 无法表达「仅可嵌套」 | 独立义务（不在本 ADR 实施） |
| B-6 | 子类覆写 `simulate_instantiate` 后二次 `instantiateAll` ⇒ `instances = std::move(...)` 丢第一批实例、`port_pairs_` 累积、`ModuleGroup` 覆盖 ⇒ TlmUnit 子类 ⛔ 不得同时用基类 inline `modules` + 自建装配 | 本 change（纪律） |
| B-7 | `ModuleGroup` instance 表**跨层同名覆盖**（F-14）⇒ 两个壳内同名 leaf ⇒ `group:` 连接跨壳错连 ⇒ 装配期「同一装配内跨层同名 ⇒ 硬错误」 | 本 change |

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 构造期注册 + `TlmUnit::on_assembled()`（per-factory Step 9）+ L1~L4 分层 + 判定顺序仅作用于 TlmUnit 端点 + `set_host` 建 parent 链 + 跨层环显式范围外** | ✅ **采用** | 构造期不受 F-12 影响；新钩子避开 F-6/F-7；判定作用域收窄保 X.21 D3 零回归；`set_host` 是内层 factory 唯一可实施落点；跨层环的范围外声明使契约闭合而非停在中间态 |
| B. 复用 `incorporate_parent` | ❌ | F-6/F-7 双调用 + `parent==nullptr` 歧义；`ADR-INC-01` 软失败与 X.21 D3 硬错误冲突；语义是「父已就位」而非「装配完成」 |
| C. 复用 `init()` | ❌ | F-6/F-7：工厂从不调用 ⇒ JSON 路径不执行；board 已调 + 无幂等守卫 |
| D. 全局「装配完成」信号 | ❌ 为**端口注册**引入 | 过晚（外层 Step 6 已过）；跨 factory 全局状态与 F-11 的全局擦除叠加。⚠️ 环检测另议（D7） |
| E. parent 链挂 `SimModule::simulate_instantiate` | ❌ | 9+ 覆写绕过（`pcie_endpoint_ip.cc:161`、`apu_soc.cc:51`、4 个 cluster）；`pcie_endpoint_ip.hh` 属冻结头 |
| F. 让内层 factory 用 `ModuleGroup` 全局表反查宿主 | ❌ | 全局表可被同名覆盖（F-14）⇒ 把正确性押在已知缺陷上 |
| G/H. 只保留 exposed（禁 L3）／只保留 inline（禁 L2） | ❌ 两者皆否 | 前：废掉用户诉求的嵌套 inline；后：F-16 父↔子不可用 L3 表达 ⇒ 功能缺口 |
| I. 端口注册放钩子 + 把 Step 6 移到 Step 9 之后 | ❌ | Step 6 结果被 7a mirror / 7b / 7c 依赖（`processed_connections` 跨阶段共享）⇒ 同时改三段输入序 |
| J. 用 `isBound()` 单布尔做禁令①的检出器 | ❌ | 不区分绑定来源（D3b）；`pair` 为 `protected` 且无 peer 访问器 |

---

## Consequences（后果 / 代价）

### 正面

- 端口注册不再依赖「JSON 写没写 `params`」⇒ 同一类在任何拓扑下行为一致。
- 业务单元自持端口 ⇒ 类型声明与运行时对象同源（X.21 D7 目标），用户可按业务命名端口。
- 判定顺序单一且**作用域收窄** ⇒ TlmUnit 连接「要么正确解析、要么硬错误」，非 TlmUnit 零变化。
- per-factory 钩子 ⇒ 无跨 factory 全局状态；嵌套无双调用；失败统一为「装配失败」。
- parent 链补齐 ⇒ `unitName()` 恢复装配路径、层次 `reset()` 递归、`TlmUnitBoundaryError` 消息含路径。
- 跨层环**显式声明为范围外 + 过渡纪律** ⇒ 契约闭合，不留不可实施的中间态。

### 负面 / 代价

- 触及 `module_factory.cc` 的 Step 4.5/6/9 与 7c（核心热文件）⇒ 回归面大。
- 新钩子引入**第三种**生命周期（`init()` / `incorporate_parent` / `on_assembled()`）⇒ 以「职责分离」压住。
- `set_host` 是对 `ModuleFactory` 的**新增公开接口**；`add_child` 需幂等，属新不变量。
- L2 依赖 X.21 D7b；判据依赖 X.21 D2 change ⇒ 实施顺序被上游锁住。
- parent 链 / tick / reset 口径把范围从「连接解析」扩到「层次语义」。

### 风险

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | D4 的行为翻转（误杀→自身命中）改掉既有配置语义 | V22-13 逐条登记 + 全量 exposed 配置回归 + 作用域限定 |
| R2 | 端口注册仍落在条件调用上 ⇒ 重演静默丢弃 | D1 构造期 + V22-2（有/无 `params` 双拓扑同结果） |
| R3 | 钩子非幂等 ⇒ 嵌套壳 pair 翻倍 + 静默覆盖 | D2 幂等 + V22-5（变异） |
| R4 | 钩子异常穿出 ⇒ `ModuleGroup` 悬垂 | D2 try/catch + V22-6/V22-7 |
| R5 | 壳已绑定端口被外层 exposed 再引用 ⇒ 合法拓扑被判死 | D3b 互斥 + 可诊断字段 + V22-14 |
| R6 | 跨层环漏检 | D7 范围外声明 + 过渡纪律 + V22-19 |
| R7 | 跨层同名 leaf ⇒ `group:` 错连 | B-7 硬错误 + V22-21 |
| R8 | 实施者把 PoC 判据套到生产路径（或新类型名含 `poc`） | D6 语境 + 命名约束 + V22-17 |
| R9 | leaf adapter 缺失 ⇒ Release 静默 + 壳无链路 | B-3 硬错误 + V22-18 |

### 回滚路径

**有行为变化的四项各自独立**（⛔ 不可写成「只有 D4」）：

| 回滚单元 | 内容 | 可独立 revert？ |
|---|---|---|
| U1 | D4 引入类型判定 + D3 的 L1 fallback | ❌ 两者**同 commit**（否则半装配） |
| U2 | D2 的 `on_assembled()`（新生命周期，限 `TlmUnit` 家族） | ✅ |
| U3 | D5 的 `set_host` + parent 链（**影响既有 JSON 装配**的 `unitName()` / 层次 `reset()`） | ✅ 但须先过 V22-23 |
| U4 | B-3（leaf adapter 缺失 → 硬错误）、B-7（跨层同名 → 硬错误）、D3b（内接+外露 ⇒ 硬错误） | ✅ 各自独立 |

无数据迁移；⛔ 不得把 U3/U4 与 U1 合并回滚（会掩盖语义变化）。

---

## Verification（可勾选验收判据）

> 编号 `V22-<n>` 独立，⛔ 不覆盖、不重编号 X.21 的 V-1~V-8。⭐ 附**决定性变异**。⚠️ **前瞻属性解除（2026-12-11）**：V22-1/2/3/12 原为「X.21 D2 change 落地前的前瞻判据（不可执行）」⇒ **该前置已落地**（`include/core/tlm_unit_packet_port.hh` 在册 · 其来源 change `cpptlm-tlm-unit-subtopology` 已归档（2026-12-05）· X.21 已 Proposed）⇒ **四条的「不可执行」属性解除**，可按判据取证；⚠️ 其中 **V22-2 的取证仍未闭合**（见 `## Status Update` 2026-12-11 条 —— 判据要求的「**未准入**」拓扑从未被装配 ⇒ 其决定性变异无判别力）。

- [x] **V22-1**（D1）：端口类型级 C++ 声明 + `mirrorExisting*`；⛔ 无 JSON 端口键；⛔ 无 `add{Up,Down}streamPort`。 （2026-12-11 回填 · 证据 §2 · ◐ 限定：TlmUnit 端口声明面）
- [x] **V22-2**（D1 ⭐）：同一类分别在**有 `params`** 与**无 `params`** 且未准入的两份拓扑下装配 ⇒ 端口注册结果**相同**；**变异**：改为只在 `set_config` 注册 ⇒ 无 `params` 那份必红。 （2026-12-11 回填 · 证据 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-verify.md` §2 + `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-handoff.md` §2 · 未准入夹具自证 `REQUIRE_FALSE(is_param_admitted(...))`（夹具 ⛔ 不进 `ensure_registered()`）· 两份拓扑注册结果相同且端口存在 · 决定性变异 M3「端口注册移入 `set_config`」⇒ **仅**「未准入 + 无 `params`」红）
- [x] **V22-3**（D1）：标签非空且非纯数字；纯数字 ⇒ 装配期硬错误。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-4**（D2）：`on_assembled()` 对每个 factory 的顶层 **`TlmUnit`** 恰好一次（计数器）；嵌套壳不被调 2 次；非 `TlmUnit` 的 `SimModule` 不被调用。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-5**（D2 ⭐）：幂等 —— 调 2 次后 pair 数 / `isBound()` / 计数不变；**变异**：去守卫 ⇒ 必红。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-6**（D2 ⭐）：钩子失败 ⇒ `instantiateAll` 返回 **false** + stderr 含壳名与组件名；进程不崩；**变异**：去掉 Step 9 的 `catch` ⇒ 必红。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-7**（D2/B-4）：失败路径**撤销本层 `registerInstance`**（`eraseInstance`）；重跑合法配置仍成功。⚠️ 全量悬垂修复归 B-4，⛔ 不作本 change 判据。 （2026-12-11 回填 · 证据 §2 · 本次新增专测 + 变异 M1 判红）
- [x] **V22-8**（D2）：JSON 拓扑下接线**不依赖** `init()`（工厂不调 `init()` ⇒ 接线仍成立）。 （2026-12-11 回填 · 证据 §2 · ◐ 读码级，无专测）
- [x] **V22-9**（D3）：L1/L2/L3/L4 分工；父 inline `connections` 引用**父自身** ⇒ 装配期硬错误；`parent.child.label` 不可表达 ⇒ 有明确报错。 （2026-12-11 回填 · 证据 §2 · 分工结构性读码 ◐）
- [x] **V22-10**（D3 ⭐）：同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误；**变异**：去校验 ⇒ 必红（静默覆盖）。 （2026-12-11 回填 · 证据 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-verify.md` §2 + `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-handoff.md` §1 · **两平面各一例**（Packet 平面命中 `src/core/module_factory.cc:2019-2023`；通用 ChStream 平面命中 `:2170-2174`）· 断言**专属守卫文案** + `source=inner-assembly` + `src_full -> dst_full`（排除 `processed_connections` 去重旁路假绿）· 决定性变异 M1 / M2b **分别**判红且绑定具体 case 名（互不牵连）· ⚠️ **指针更正**：本 ADR `:340` 所记「通用（非 Packet）平面亦仅有读码级守卫 `:1250-1262`」经实测**不成立**（关掉 B-9 后用例仍全绿 ⇒ B-9 对该场景**不承重**）⇒ 实际承重 = `:2170-2174`，**以本行为准**）
- [x] **V22-11**（D3）：exposed label 跨顶层全局唯一；同模块内 exposed label ≠ 自身标签；违例 ⇒ 硬错误；既有配置零新增报错（同批取证）。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-12**（D4 ⭐）：判定顺序 = 类型 → 自身 → exposed，且**仅 TlmUnit 端点**生效；**变异**：恢复旧顺序 ⇒ 必红；**负例**：非 TlmUnit 端点引用自身标签仍 `WARN` 静默丢弃（Step 6 fallback 不启用）。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-13**（D4）：行为翻转清单（「声明过 exposed + 引用自身标签」硬错误① ⇒ 自身命中）逐条登记；既有 exposed 配置（`cep_mesh_e2e` / `cep_ssp_e2e` / `dgpu_board_v1` / `example_simmodule_nested_2level` / `..._3level_static`）+ `test_simmodule_exposed_port_wiring.cc` 全量回归。 （2026-12-11 回填 · 证据 §2 · 翻转清单 ◐）
- [x] **V22-14**（D3b）：壳 `on_assembled()` 绑定集 ∩ exposed 可达集 = ∅；绑定来源可区分（binder tag 或「已内接不得外露」判定）；⛔ 单靠 `isBound()`；孙层再暴露**不受本 ADR 禁止**（归 X.21 D2）；既有配置零新增报错（同批取证）。 （2026-12-11 回填 · 证据 §2 · 本次新增正向专测 + 变异 M2/M3 各自判红）
- [x] **V22-15**（D5）：JSON 装配后 `unitName()` 含父链全路径；`TlmUnitBoundaryError` 含该路径；`reset()` 递归覆盖 leaf 且**不双复位**（`children_` 递归与 `internal_factory` 两条路径幂等）；重复装配不重复 `add_child`。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-16**（D5）：壳 `tick()` 驱动内层 leaf（计数递增）。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-17**（D6）：PoC 零注册断言保持绿（F-19）；新生产类型名**不含 `poc` 子串**；`--list-types` 在 `cpptlm_sim` 与 `cpptlm_tests` **两二进制分别取证**。 （2026-12-11 回填 · 证据 §2 · 双二进制取证）
- [x] **V22-18**（B-3 ⭐）：leaf 类型未注册 `ChStreamAdapterFactory` ⇒ 装配期硬错误；**变异**：还原 Step 7a `DPRINTF+continue` ⇒ 必红；既有配置零新增报错（同批取证）。 （2026-12-11 回填 · 证据 §2 · main spec 正文已合并 + 正/负例绿）
- [x] **V22-19**（D7）：per-layer 环检测覆盖每层；跨层环形态有**显式报错或文档禁令**（⛔ 不得静默栈溢出）；过渡纪律可 grep 到。**证据（2026-12-08 回填）**：`cpptlm-tlm-unit-subtopology` 归档（AC-10 PASS —— PPR-13 跨实例环 / PPR-14 自环 / **嵌套层内环 ⇒ 每层各自检测**）+ 本 ADR `:125`（跨层环**声明为范围外**）+ `:127`（**过渡纪律**：嵌套壳 + 跨层回边 ❌ 禁用，文档级禁令）。
- [x] **V22-19b**（D7 · 方向维度 · **2026-12-08 新增可勾载体 + 回填**）：① 合法双向单元对 ⇒ 装配**成功**；② 同方向 `A→B→A` ⇒ 硬错误 + stderr 含环路径；③ 判定 SHALL 复用 `classify_endpoint`；④ 判据逻辑 SHALL 存在于 `public static` 纯函数且可由合成边表直接断言。**证据**：`cpptlm-tlm-unit-directional-cycle-detection`（2026-12-08 归档，**15/15 AC PASS**，`.rddf/reviews/cpptlm-tlm-unit-directional-cycle-detection-verify.md`）—— ① = AC-1 / PPR-16；② = AC-1 + AC-4 / PPR-13（WHEN 收窄为「**同一方向子图内**」）；③ = **落点分解**（依据 = 本 ADR 2026-12-07 SU 的「**分工（不得混称「复用」）**」条：spec 的「复用 `classify_endpoint`」指**模块级平面归属**，**端口级类型判定是新增能力**；与 main spec `:112` 一致）：**模块级平面归属**复用 `classify_endpoint`（分类入口 = Step 5 `:759` / Step 7c `src/core/module_factory.cc:1716`/`:1722`；Step 6 L1 为既有直连路径，其模块级归属走 `dynamic_cast<TlmUnit*>`）＋ **端口级类型判定**用 `dynamic_cast<TlmUnitPacketPortInitiator/Target>`（requirement 明列为**新增能力**，落在同一端点解析阶段；AC-8 / **PPR-17**：裸 `MasterPort` 一端 ⇒ **硬错误**，原 `is_tlm_pkt_port` 盲区**不再静默漏检**）；④ = AC-5（`public static detect_cycle(const std::vector<CycleEdge>&)`，同输入同输出 + 入参未改）+ AC-12（合成边表覆盖空图 / 单点 / 自环 / 2-环 / 3-环 / 链 / 多连通分量 / 跨两子图）。⚠️ **判据内容零变更（Verification 条目 +1）** —— V22-19b 早已在 2026-12-07 SU 的 Decision 段「判据补充」条**定义**（原文未动），本条只补**可勾载体 + 回填状态**；与 V22-19 的分层 = **per-layer（每层各自）** vs **方向（请求/响应子图各自）**，非重复。
- [x] **V22-20**（冻结面 ⭐）：**有效冻结头零 diff** —— 有效真实路径 = `ADR-DGPU-08` §2.4 的 **4 头**（**5 → 4** 收窄 · 依本 ADR 2026-12-15 SU 裁定「以本条为准」）：`include/abi/cpptlm_emulator.h`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_display_device.hh`；⚠ `include/tlm_legacy/pcie/pcie_endpoint_ip.hh` 契约上**不属**该 4 头冻结集（IC5 manifest 原作的 `include/tlm/gpu/pcie_endpoint_ip.hh` 自始磁盘不存在 ⇒ 非真实冻结载体）—— ⚠ **2026-12-15（SU 裁定时）** 仍被 `test_cep_module_factory_seam.cc` 的 frozen 向量与 `test_tlm_unit_kernel.cc` 的 A-13 `must_not_change` 机器锁着；**该两处锁已于 d7 AC-2 / AC-3 移除**（frozen 向量现为 3 个真实 PCIe 头 · A-13 现为 4 头冻结集）⇒ **当前已不在锁内**；`simulate_instantiate` 签名不变（锁源 = `include/core/sim_module.hh:104-107`，`pcie_endpoint_ip.hh` 的 `override` 属 IC5）；**变异**：签名改 `bool` ⇒ 编译必红。⚠️ **2026-12-11 回填时点**的 IC5 载体（`test_cep_engine_and_numbering_contract.cc`）里的 `include/tlm/pcie/pcie_bundles_tlm.hh` 与 `include/tlm/gpu/pcie_endpoint_ip.hh` **磁盘不存在** ⇒ 该两条 `file_modified` 断言恒真（假绿），⛔ 不得引用为证据；**该载体现已改为 3 个真实 PCIe 头**（d7 AC-2）⇒ 假绿随载体修正而消解（⚠ 本条保留为**历史事实**记录）。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-21**（B-7）：同一装配内跨层同名实例 ⇒ 硬错误（`group:` 连接不得跨壳错连）；既有配置零新增报错（同批取证）。 （2026-12-13 回填 · 操作语义以 2026-12-10 SU（`:323`/`:329`）+ 2026-12-11 SU（`:376-380`）+ 2026-12-12 SU 为准，⛔ 非按本条字面全称读法 · 证据见 `## Status Update` 2026-12-13 条 + `.rddf/reviews/ADR-X.22.md` §十二 · ◐ 限定：R7 **部分闭合** —— 本条关闭的是「歧义引用」面；「跨壳错连」面**未关闭且未证实**）
- [x] **V22-22**（B-6）：TlmUnit 子类同时用基类 inline `modules` + 自建装配 ⇒ 被拒（或文档禁令可 grep）。 （2026-12-11 回填 · 证据 §2）
- [x] **V22-23**（D5 ⭐）：既有 JSON 装配在 parent 链落地**前后**，`reset(hierarchical)` / `tick()` 行为一致（`configs/dgpu_board_v1.json`、`example_simmodule_nested_2level.json`、`..._3level_static.json` + `apu_soc`/cluster 系），差异项逐条登记；**变异**：去掉 `set_host` ⇒ 必红。 （2026-12-11 回填 · 证据 §2 · ◐ 变异无专测已登记）

---

## 关联

- **承接（不重裁）**：`ADR-X.21`（D1~D8 + `## Status Update` 2026-12-04 的环检测义务）；**前置依赖 = X.21 的 D2 change**（`TlmUnitPacketPort`）。
- **复用（不改）**：`ADR-X.15`（exposed 端口 + `findInternalPath` + `isBound()` + **单层限制 D6②**）、`ADR-X.17`（参数 read-declares / `param_admission`）。
- **相邻**：`ADR-X.20`（事务层内核；A-18③ 装配路径）、`ADR-X.18`（转发方向）、`ADR-INC-01`（`incorporate_parent` 既有语义，⛔ 不改）。
- **冻结面**：`ADR-DGPU-08` §2.4 组 与 `INV-CEP-07-IC5` 组（两组不同，F-18）。
- **设计目标**（🟡 部分实施，2026-12-07）：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.3 —— subtopology 已落地 G1/G1b/G1c + 端口子类 + 所有权/环检测；⚠️ G3 `payload_type` 未实施；业务拓扑 / JSON 装配面 / 时序未实施；`docs/architecture/17-tlm-unit-poc-verification.md`（doc17：PoC ⛔ 不实现 `TlmUnitPacketPort`、⛔ 不改 `ModuleFactory` 装配）。
- **真源**：`docs/architecture/15-tlm-unit-architecture.md`。

## Status Update

- **2026-12-07 · 补 D7 的方向维度（由「装配期环检测方向性」缺陷触发；**本 ADR 正文不改**，D7 原文仍有效）**：
  - **缺口（本 ADR 的留白，非错误）**：D7 的「图模型口径」写「出向图 = `connections[]` 建成的 `PortPair` 边」——「出向」二字**预设了方向**，而 D7 通篇**未定义方向从哪来** ⇒ 方向在 D7 面属**留白**。实现侧对应物 `src/core/module_factory.cc:1942-1999`（三色 DFS）**不区分方向**：边方向 = `PortPair` 的 `side_a→side_b`，而 5 个建 pair 点（`:1000/1568/1580/1735/1898`）**一律**把 src / master / initiator 放 `side_a` ⇒ 任何「A 请求给 M + M 响应回 A」的**合法**双向单元对被合成 `A→M→A` 的 2-环 ⇒ **误拒**。
  - **裁决（补 D7，不改 D1~D8）**：装配期环检测 SHALL **按方向子图分别进行** —— 出向图先按方向分类，再在**各方向子图内分别判环**；「方向」SHALL 为**显式声明**（端口级 C++ 方向属性，见下条）⇒ ⛔ 不得由**端口名后缀**推导（`ADR-X.18` 选项 C 已否决命名承载）、⛔ 不得由 **Master/Slave 角色**推导（角色 ≠ 方向语义）、⛔ 不得由 **pair 结构或端点标签形态**推导（合法双向对与真·请求 2-环在端口 C++ 类型 / 端口身份 / pair 拓扑上**同构** ⇒ 结构性不可推导）。
  - **方向来源 = 端口级 C++ 方向属性**（4 条定死，缺一即留未定义态）：
    1. **落点**：属性**仅**定义在 `TlmUnitPacketPortInitiator` 上（⛔ **不**扩到 `SimplePort` / `MasterPort` / `SlavePort` ⇒ blast radius 不扩到全部端口；⚠️ **`TlmUnitPacketPortTarget` 不携带方向参数** ⇒ 与第 2/4 条一致，不存在「两端不一致」态）；⇒ 装配期**不可省、不可拼错**（漏标 = 编译错或构造期抛）。与 `ADR-X.21` D7「端口声明 = 类型级 C++」**同构** ⇒ 方向归 C++ 端口声明面，⛔ 不落 JSON、⛔ 不改 `connections[]` 形状 ⇒ `ADR-X.21` D1「⛔ 无第二套连接键」**不受影响**。
    2. **语义（对齐物理事实）**：**initiator/master 侧**端口（`side_a`）声明「本端口在**其唯一 `PortPair`** 上**发起**的是请求还是响应」= 该 pair **承载**的方向；⛔ target/slave 侧**不**携带方向属性（⇒ 不存在「两端声明不一致」态，见第 4 条）；⚠️ 物理 pair **仍双向可流**（`SimplePort::send → 对端 recv`，`include/core/simple_port.hh:57-63`；`TlmUnitPacketPortInitiator` 既 `send` 又 `recvResp`，`include/core/tlm_unit_packet_port.hh:28,67-76`）⇒ 属性**只**决定该 pair 的边**进入哪个方向子图**，⛔ **不**意味着「该端口只收或只发」。
    3. **边分类规则（可机判）**：一条 pair 的方向 = 其 **initiator/master 侧**端口（即 `PortPair` 构造第一参 = `side_a`；5 个建 pair 点**一律**把 src / master / initiator 放 `side_a`，`:1000/1568/1580/1735/1898`（5 处已逐处核实））的方向属性；该 pair **只**进入**这一个**方向子图 ⇒ 每 pair 在每子图**至多一条边** ⇒ 判环在子图上进行。**前提「一端口一 pair」在 TlmUnit Packet 路径成立**：`module_factory.cc:1728-1733` 的 `isBound()` 守卫（任一端已绑定 ⇒ `fail_hard`）⇒ 端口级属性等价于连接级方向。
    4. **缺失行为 = fail-loud**：方向属性缺失 ⇒ **硬错误**（⛔ 不得静默把边丢出两个子图 ⇒ 静默漏检）；**两端不一致态不存在**（属性只在 initiator/master 侧声明 ⇒ target/slave 侧不携带方向属性）。
  - **裸端口端点的处置（排除「有边无方向」）—— 机制与落点须分开写，否则实施会漏**：
    - **现状（真实状态，⛔ 勿误读为「classify_endpoint 无类型判定」）**：`classify_endpoint`（`src/core/module_factory.cc:614-670`）是**模块级**分类（kind 0/1/2/-1），**已含** ① TlmUnit 类型判定（`:630`）；但其 ② 分支（`:635`）**命中 TlmUnit 自身 PortManager 标签即 `return 2`，不做端口级类型判定** ⇒ 一个**已注册的裸 `MasterPort`** 同样返回 2 ⇒ **不抛错**。`is_tlm_pkt_port`（`:673-677`）是**端口级** `dynamic_cast`，也**不拒**「模块是 TlmUnit 但端口非 `TlmUnitPacketPort*`」。
    - ⇒ **该硬错误两个既有机制都不产生** ⇒ 必须**新增**：在 **② 分支（或端点分类阶段）** 对解析到的端口做**端口级类型判定** —— 命中但端口非 `TlmUnitPacketPort*` ⇒ **硬错误**。
    - **落点 = 端点分类阶段**（Step 5/6 的 TlmUnit 端点判定处），⛔ **不是**环检测的图构造 —— 「TlmUnit + 裸端口连**非** TlmUnit 模块」这类边**不进** TlmUnit 出向图（另一端非 TlmUnit）⇒ 只在图构造时检查会**结构性漏检**。
    - **分工（不得混称「复用」）**：spec 要求的「判定 SHALL 复用 `classify_endpoint`」指**模块级平面归属**；**端口级类型判定是新增能力**，⛔ 不得声称「复用 `classify_endpoint`」即已获得该硬错误。
    - ⚠️ 这是**新增**约束（`ADR-X.21` D3 的字面「裸名无端口」指**没有端口**，非「端口非 Packet 类型」）⇒ 落 **spec MODIFIED 的 requirement 正文**（见下），⛔ 不改 `ADR-X.21` D3 正文。
  - **属性的用途限定（关键）**：该属性**仅**作装配期结构标注（喂环检测）⇒ ⛔ **绝不用于推导、覆盖或校验 `Packet::type`**（`ADR-X.18` D1 的唯一运行时真源）⇒ 端口属性与 `Packet::type` 不是「同一事实两套真源」，而是「端口**承载**哪类方向」（结构事实）与「这一笔**事务**是请求还是响应」（实例事实）之别，后者不被前者决定。`ADR-X.18` 已就此追加**窄口径豁免**（见其 2026-12-07 SU）。
  - **义务口径 = 健全但不精确（显式接受残余误拒）**：方向分解消掉「合法双向单元对」这类误判，**消不掉**「运行时被应答单元截断的环」（环 `A→B→C→D→A` 中若 `A` 是应答方 ⇒ 运行时不转发 ⇒ 无 livelock，但请求子图仍是 4-环 ⇒ 被拒）。「某单元转发还是终止」是 codec 运行时行为，**不是**端口属性 ⇒ 装配期不可知 ⇒ ⇒ 义务口径写成「拦截**结构性**成环」，残余误拒**显式接受**为已接受代价（⛔ 不得按「精确判环」审这条判据）。
  - **spec 面（binding，SU 不够）**：`openspec/specs/tlm-unit-packet-plane/spec.md` 的 `tlm-unit-assembly-cycle-detection` requirement 与 **PPR-13**（WHEN「`connections[]` 形成 `A → B → A`」）**必须 `## MODIFIED`** —— ① WHEN 收窄为「**同方向** `A → B → A`」；② 新增正例场景「合法双向单元对 ⇒ 装配**成功**」；③ requirement 正文加「边两端必为 `TlmUnitPacketPort*`（方向属性载体）⇒ 否则装配期硬错误」；④ 判定 SHALL 复用 `classify_endpoint` **确定平面归属**（见下条漂移处置）。
  - **载体（⚠️ 不得落 `json-assembly`）**：该 MODIFIED + 方向子图实现 + `classify_endpoint` 对齐的载体 = **新建** change **`cpptlm-tlm-unit-assembly-cycle-direction`**。⛔ **不得**落 `cpptlm-tlm-unit-json-assembly` —— 其范围纪律**显式排除** Packet 平面本体与 per-layer 环检测（`.rddf/improvement-suggestions.md:109`「`subtopology` ⛔ 不含 JSON 装配面；`json-assembly` ⛔ 不含 Packet 平面本体与跨层环检测」（user 拍板 2026-12-04）+ `.rddf/improvements/cpptlm-tlm-unit-json-assembly.md` 的 Out of Scope「`TlmUnitPacketPort` / 平面守卫 / 所有权 / latency / **per-layer 环检测** ⇒ `cpptlm-tlm-unit-subtopology`（前置）」）；而前置 `cpptlm-tlm-unit-subtopology` **已归档**（`openspec/changes/` 现仅 `archive/`）⇒ ⛔ 本义务**当前无任何活载体** ⇒ 必须新建 change（`.rddf/improvement-suggestions.md` 的登记 + improvement 草稿属 **planner** 职责，不在 architect 写集 ⇒ 交接项）。`json-assembly` 保持**前置依赖**（其 V22-19/AC-12 只验证「钩子所建 pair 已入图」）。⚠️ `openspec/specs/**` 亦不在 architect 写集 ⇒ MODIFIED 落该新 change 的 **delta spec**（`specs/tlm-unit-packet-plane/spec.md`），由归档合并进 main spec；⛔ 不得只改实现而留下契约与实现互相矛盾。
  - **附带（既存 spec↔实现漂移，决策 = 修）**：requirement 要求「判定 SHALL 复用 `classify_endpoint`」，实现用的是另一谓词 `is_tlm_pkt_port`（`src/core/module_factory.cc:673-677`，纯 `dynamic_cast`）⇒ 覆盖面不同（后者不含「模块是 `TlmUnit` 但端口非 `TlmUnitPacketPort*`」）⇒ 一个用裸 `MasterPort` 的 `TlmUnit` 派生类，其边**既不进环检测、也不进跨平面守卫** ⇒ 实现**对齐 spec**（复用 `classify_endpoint`），落同一 change。
  - **判据可执行化**：环检测 SHALL 抽为 **`public static` 纯函数**（入参 = 边表，出参 = `optional<string>` 环路径），用**合成边表**直接测正/反例 ⇒ 不依赖「生产 `TlmUnit` 经工厂装配」这一当前**不存在**的前置（全仓唯一 `TlmUnit` 派生类是 `poc::PocTlmUnit`，不进注册表 ⇒ 当前**无**经工厂装配的 `TlmUnit` Packet 边可供遍历）。先例：`include/core/module_factory.hh:344-351`（`validate_bridge_metadata` / `check_bridge_id_collision` 同为 public static，理由明写「判据逻辑不可只存在于装配流程的局部变量里」）。
  - **判据补充（不改 V22-19 原文）**：V22-19 的 **per-layer** 口径**不变**；方向维度的补充判据 = **V22-19b** —— ① 合法双向单元对 ⇒ 装配**成功**；② 同方向 `A→B→A` ⇒ 硬错误 + stderr 含环路径；③ 判定 SHALL 复用 `classify_endpoint`；④ 判据逻辑 SHALL 存在于 `public static` 纯函数且可由合成边表直接断言。
  - ⛔ **不改变**：本 ADR D1~D8 正文、V22-1~V22-23 判据集合、Proposed 定位与既有回滚路径（U1~U4）；D7 的「跨层环显式范围外」与过渡纪律**不变**（本次只补 per-layer 面内的方向维度）；B-1~B-8 缺口表**不变**。
  - **关联**：`ADR-X.18`（2026-12-07 SU · 选项 C 窄豁免 + E-1 重议结论）、`ADR-X.21`（2026-12-07 SU · 方向属端口声明 = D7 延伸）、`ADR-X.23`（端口所有权与生命周期，独立议题）。
- **2026-12-07 · 上述 SU 条的 oracle 复审处置（APPROVE · 0 BLOCKER · 3 条 SHOULD_FIX 与本 SU 相关）**：
  - **SF-1（载体指派错误 ⇒ 义务无活载体）已修**：原写「落 `cpptlm-tlm-unit-json-assembly` 的 delta spec」**无效** —— 该 change 的范围纪律**显式排除** Packet 平面本体与 per-layer 环检测（`.rddf/improvement-suggestions.md:109`「`json-assembly` ⛔ 不含 Packet 平面本体与跨层环检测」（user 拍板 2026-12-04）+ `cpptlm-tlm-unit-json-assembly` 草稿 Out of Scope），而前置 `cpptlm-tlm-unit-subtopology` **已归档** ⇒ 义务无活载体 ⇒ 载体改为**新建** change **`cpptlm-tlm-unit-assembly-cycle-direction`**（json-assembly 降为**前置依赖**）。
  - **SF-2（方向属性归属面 + 边分类规则未决）已修**：本 SU 已定死 4 条（落点仅 `TlmUnitPacketPort*` / 语义为「在其唯一 pair 上发起的是请求还是响应」/ 边分类取 `side_a`（initiator/master）侧属性且每 pair 只进一个子图 / 缺失即 fail-loud），并新增「裸端口 TlmUnit 端点 ⇒ 装配期硬错误」以排除「有边无方向」。
  - **SF-6（措辞与端口物理双向性冲突）已修**：原写「该端口只承载请求或只承载响应」与物理事实（`TlmUnitPacketPortInitiator` 既 `send` 又 `recvResp`；物理 pair 双向可流）冲突 ⇒ 已改为「在其唯一 `PortPair` 上**发起**的是请求还是响应；属性**只**决定该 pair 的边进哪个方向子图」。
- **2026-12-07 · 上述 SU 条的 critic 处置（APPROVE_WITH_CONDITIONS · `mergeable: yes` · `scope_exceeded: true` · 0 BLOCKER）**：
  - **SF-1（措辞未传播 ⇒ 三份 ADR 相反陈述）已修**：与 `ADR-X.18` / `ADR-X.21` 的 SU **统一**为正口径（initiator/master 侧 / 物理 pair 仍双向可流）。
  - **SF-2（第 1 条与第 2/4 条二义）已修**：第 1 条收窄为「**仅** `TlmUnitPacketPortInitiator`；`Target` **不携带方向参数**」。
  - **SF-3（「裸端口 ⇒ 硬错误」的机制与落点不自洽）已修**（已读码核实）：现状 = `classify_endpoint`（`src/core/module_factory.cc:614-670`）**模块级**分类且**已含**类型判定（`:630`），但 ② 分支（`:635`）命中 TlmUnit 自身端口即 `return 2`、**不做端口级判定** ⇒ 已注册的**裸** `MasterPort` 同样返回 2 而**不抛错**；`is_tlm_pkt_port`（`:673-677`）亦不拒 ⇒ **两个既有机制都不产生该硬错误** ⇒ 必须**新增**端口级类型判定，**落点 = 端点分类阶段**（Step 5/6），⛔ 不是环检测图构造（否则「TlmUnit + 裸端口连非 TlmUnit 模块」结构性漏检）；spec 的「复用 `classify_endpoint`」只指**模块级归属**。
  - **SF-4（F-3/D4 事实前提过期）—— `scope_exceeded: true`**：⛔ **不改** 本 ADR 既有正文（改它 = 重开已闭环评审）⇒ 记 backlog；实质（实施方会把「已有模块级类型判定」误读为「无类型判定」）已由 SF-3 的新条文**消解**。
- 2026-12-07 · **C2 载体名最终裁定（指针修正，不改决策）**：上文 SU 条与 SF-1 写的载体名 `cpptlm-tlm-unit-assembly-cycle-direction`，与 user 拍板（2026-12-07 · `improvement-suggestions.md` 装配面硬化批次：两份改名，去掉与 `ADR-X.19` 撞名且与事实相反的 `legacy`）后的**实际 improvement 名** `cpptlm-tlm-unit-directional-cycle-detection` 不一致 ⇒ **以 `cpptlm-tlm-unit-directional-cycle-detection` 为权威名**（草稿：`.rddf/improvements/cpptlm-tlm-unit-directional-cycle-detection.md`）。原 SU 文字**保留作历史记录**（与审稿报告 `.rddf/reviews/ADR-X.22.md` 互为证据），本条为最终裁定。
  - ⚠️ **本 ADR 元数据的 `关联 change: backlog: cpptlm-tlm-unit-json-assembly` 不变** —— 正文 D1~D8 / V22-1~V22-23 仍归 `json-assembly`（该 improvement 仍存在、仍为 P1 阻塞）；C2 只承接 2026-12-07 SU 的**方向维度**。
- 2026-12-07 · **方向属性语义修正（A4 · 覆盖上文「其唯一 `PortPair`」错误依赖）**：上文 SU 第 2 条写「本端口在**其唯一 `PortPair`** 上**发起**的是请求还是响应」——「唯一 pair」前提**仅在 TlmUnit Packet 分支（`src/core/module_factory.cc:1729-1733`）与 exposed 分支（`:1875-1876`）成立**（两处均有 `isBound()` 守卫）；**Step 6 通用路径无该守卫**（`:993-1004` 仅按 `(src_full, dst_full)` 去重；`PortPair` 构造**无条件** `bind`、二次连接**静默覆盖** —— `include/core/simple_port.hh:35-38,52-53`；`ADR-X.23` F-19）⇒ 「唯一」**不是全局事实**，⛔ 不得据此推断所有端口都一 pair 一端口。
  - **最终语义表述（以本条为准；上文第 1/4 条与**用途限定**（⛔ 不用于推导 / 覆盖 / 校验 `Packet::type` —— `ADR-X.18` D1 是方向的唯一运行时真源）**均不变**）**：**initiator/master 侧**端口（`side_a`，`PortPair` 第一参）声明「**本端口发起的流量**是请求还是响应」= 该 pair **承载**的方向；该属性**只**决定 pair 的边进入哪个方向子图（物理 pair **仍双向可流**）；⛔ target/slave 侧**不**携带方向属性（⇒ 不存在「两端声明不一致」态）。
  - **边分类的适用边界**：第 3 条「每 pair 只进一个子图」在**一端口一 pair** 时良定义；一端口多 pair（仅非 TlmUnit Packet 路径可能出现）时，该端口的**单个**属性被多条边共享 ⇒ 无法表达「不同 pair 承载不同方向」；且被覆盖的孤儿 pair 是**幽灵边**（`send` 已改路，`include/core/simple_port.hh:57-63`）⇒ 其方向语义**不可信**、处置**未定义** ⇒ 由 C2 的 AC-14 盲区③显式登记，⛔ 不得静默按某一条处理；也⛔ 不得据此把多 pair 判为硬错误（该既存债务已由 `ADR-X.23` F-19 **登记**；其修法不在本 ADR 范围 —— X.22 B 表未列该项）。
  - ⚠️ **跨 ADR 口径**：`ADR-X.18`（`:230`）与 `ADR-X.21`（`:185`）2026-12-07 SU 中的「其在**唯一** `PortPair` 上发起」为同一措辞的复制，**一并由本条覆盖**（跨 ADR 以本条为准）；⛔ 本条不改其正文（ADR 不可变）。
  - ⚠️ **不改上文 SU 文字**（与审稿报告 `.rddf/reviews/ADR-X.22.md` 互为证据），本条为最终口径。
- 2026-12-07 · **B-9 登记（F-19 修法归属 · 消除 X.22↔X.23 双向推诿）**：`ADR-X.23` F-19 **转述**（原文：「同一端口可被**两个** pair 绑定、第二次 `bind()` 静默覆盖 ⇒ 第一个 pair 成「孤儿」但仍在 `port_pairs_`、仍被环检测读 ⇒ 属主只释放一次（**无** double-free）」）：本轮核定其含义为 **`src` 侧被改路 ⇒ 单向半孤儿**（`dst1` 侧仍持 pair1、`dst1.send()` 仍落到 src）；`ADR-X.23` 把修法归「本 ADR B-* 族」，但正文 B 表（B-1~B-8）无对应项 ⇒ **双向推诿、无落点**。
  - 📍 **索引**：B-9 **不在正文 B 表**（表内仅 B-1~B-8）；检索 `B-9` 即本段（ADR 不可变，⛔ 不改正文 B 表）。
  - **缺口**：Step 6 通用路径（`src/core/module_factory.cc:993-1004`）建 `PortPair` 前无 `isBound()` 校验；`PortPair` 构造对两端**无条件** `bind`（`include/core/simple_port.hh:51-54`），`bind` 本身亦无守卫（`:20-23`），`send` 按当前 `pair` 路由（`:57-63`）。同一 `src_port` 连两个 `dst_port` 时（wildcard/group 为 src 建**一个**默认端口 `:924-934`），第二个 pair 覆盖 `src` 侧绑定。
  - **修法（窄）**：Step 6 建 pair 前加与 Packet 分支（`:1729-1733`）同款的**两端**守卫（`src_port->isBound() || dst_port->isBound()` ⇒ 硬失败）；exposed 分支（`:1875-1883`）用 `connection_failed` 同效通道（⛔ 非 `fail_hard`）。⇒ 使「一端口一 pair」在 **Step 6 通用路径**成立。
  - ⚠️ **不在本条范围（未覆盖面）**：Step 7b 的 ChStream 建 pair（`:1568-1569` 请求 / `:1580-1581` 响应）同样无守卫，且单端口 ChStream 模块在 `:1545-1549` 被强制 `idx=0` ⇒ 同一 `ch_req_out[src][0]` 可被多 dst 复用。⇒ B-9 **不是全路径不变量**；Step 7b 的同类问题**另立登记**（登记处 = `.rddf/improvement-suggestions.md`），不由本条默认覆盖。
  - ⚠️ **既有配置处置（实施前置，⛔ 不得以放宽守卫换绿）**：`configs/wildcard_patterns.json` 的 `shared_l1 → group:mems`（1 src ↔ mem0/mem1 两 dst）今天依赖「第二次静默覆盖」；加守卫后该连接**必硬失败** ⇒ 现绿判据 `test/test_load_new_configs.cc:157-160` 与 `:208-227`（`REQUIRE(factory.instantiateAll(config))`）会红 ⇒ B-9 的实施 change **必须同批**改写该拓扑（如经多端口模块表达）并更新该测试期望；⚠️ 改写须**保留 `group:` 形态**，否则 `test/test_load_new_configs.cc:169-178` 的 `has_group_ref` 断言会反向失败（或同批改该断言）。
  - **归属与载体**：装配面纪律 ⇒ 本 ADR B-* 族（**B-9**）；⛔ 不由 `ADR-X.23` 承载（该 ADR 管端口所有权/生命周期）⇒ **载体待 planner 立项**（planner 须在 `.rddf/improvement-suggestions.md` 登记；本 ADR 不代写）。
  - **与 `json-assembly` D3b 的去重裁定**：`json-assembly` **草稿**对 D3b 的取舍（`.rddf/improvements/cpptlm-tlm-unit-json-assembly.md:59`）= 「唯一实施 = binder tag + 二次绑定断言（`PortPair` ctor 或端口侧 bind guard）」—— ⚠️ 本 ADR D3b 正文为「MUST **二选一**」（`:94`），取舍在草稿层；该实施与本条修法同效 ⇒ **若 D3b 先落地，B-9 视为被覆盖而关闭**（⛔ 不另立 change、不出现两套硬失败消息）；**否则** B-9 为 Step 6 窄修。
  - **与 A4 的关系**：A4 已声明「一端口多 pair 时方向属性处置未定义」；B-9（或 D3b）落地后该未定义态消失 ⇒ C2 的 AC-14 盲区③**可退役**，但退役**前置** = 同批修正 AC-14③ 中「`:1729` 保证 TlmUnit Packet 路径」的错误陈述（L1 直连走 Step 6，锚点 `test/test_tlm_unit_packet_plane.cc:531-541`）。
  - **边界**：B-9 与 C1（端口所有权）/ C2（环检测方向）**不相交**；⛔ 不并入 C1 或 C2；但 C2 的 AC-14 盲区③以「B-9 未修」为登记前提。
- 2026-12-07 · **实施进度登记（core-consolidation 归档）**：`cpptlm-tlm-unit-core-consolidation` 已归档（2026-12-06，M1~M3：外部 Packet 端口唯一化 + `PacketReleaseGuard` 下沉 + 壳端口下沉；delta `tlm-unit-port-ownership-single-source` 合并进 `openspec/specs/tlm-unit-port-consolidation/`）⇒ 本 ADR 的实施状态：**D7 的 per-layer 环检测已由 subtopology 落地**（AC-10 PASS：PPR-13 跨实例环 / PPR-14 自环 / 嵌套层内环每层各自检测）；**方向维度（V22-19b + `tlm-unit-packet-plane` spec MODIFIED）归 C2 `cpptlm-tlm-unit-directional-cycle-detection`**（⛔ 不归 json-assembly —— 其 Out of Scope 显式排除 per-layer 环检测，见本文 SF-1 裁定）；**json-assembly 范围的 D1（`param_admission` 部分）/ D2 / D3b / D4 / D5 / D6 / B-3 / B-7 未实施**；M1~M3 已由 core-consolidation 落地；M4/M5/M6 已移出为后续独立 change。⇒ 本 ADR 仍 **Proposed**，转 Accepted 前置 = **json-assembly 归档 ∧ C2 归档 ∧ V22 判据全勾**。⚠️ **与 B-9 的去重仍有效**：D3b 的 binder tag 未实施 ⇒ B-9 当前不被覆盖。⚠️ **依赖方向澄清（2026-12-07）**：上文 SF-1 的「`json-assembly` 保持**前置依赖**」易读反 —— 实际依赖 = **`json-assembly` 依赖 C2**（C2 的方向机制是其环检测 D7 的前置；C2 自身**不依赖** json-assembly，其 AC-3 走 `TlmUnitProbe` 工厂路径）⇒ 推进顺序 = **C2 先、json-assembly 后**（与 `ADR-X-SUMMARY` TlmUnit 族第 6 条一致）。
- 2026-12-08 · **实施进度登记（C2 归档 · V22-19b 载体补全 + 回填）**：`cpptlm-tlm-unit-directional-cycle-detection` 已归档（2026-12-08，**15/15 AC PASS**，验收报告 `.rddf/reviews/cpptlm-tlm-unit-directional-cycle-detection-verify.md`；实现 commit `12d12a4c`，main spec `tlm-unit-packet-plane` 的 `tlm-unit-assembly-cycle-detection` requirement 经 `## MODIFIED` 合并，新增 PPR-16 / PPR-17 / PPR-18 且 PPR-13 的 WHEN 收窄为「同一方向子图内」）。
  - **载体名修正（⛔ 不改旧条，按 append-only 记；权威依据 = 同段「**C2 载体名最终裁定**」条 —— 该条已裁定以 `cpptlm-tlm-unit-directional-cycle-detection` 为权威名）**：2026-12-07 SU 的「载体」条指派的载体名为 `cpptlm-tlm-unit-assembly-cycle-direction`，**实际落地名 = `cpptlm-tlm-unit-directional-cycle-detection`**（同域同义改名，非两个载体）⇒ 「载体」条原文「本义务当前无任何活载体 ⇒ 必须新建 change」的交接项**已闭环**。
  - **V22-19b 载体补全**：该判据此前只在 Decision 段的「判据补充」条有**定义**、Verification 段**无可勾条目** ⇒ 方向维度的实现无 ADR 判据面载体（与 X.18 / X.21 的「change 已归档但 ADR 判据未回填」同型）。本轮**新增可勾条目 + 回填**（`[x]`），⚠️ **判据内容零变更（Verification 条目 +1）**（定义原文未改；只补可勾载体与回填状态）。
  - **V22-19 一并回填**（`[x]`）：⚠️ 超出「V22-19b 载体」的字面批准范围，属**同批一致性收口**（依据 = 2026-12-07 实施进度登记条已登记的 subtopology AC-10；只勾 V22-19b 而留 V22-19 未勾会与该条矛盾）。per-layer 每层各自检测 = `cpptlm-tlm-unit-subtopology` AC-10；跨层环 = 本 ADR `:125` 范围外声明 + `:127` 过渡纪律（文档级禁令）。与 V22-19b 的分层 = **per-layer** vs **方向子图**，非重复。
  - **判定口径澄清（Decision 段「附带」条的闭环）**：该段原决策是「实现对齐 spec（复用 `classify_endpoint`）」，因为旧谓词 `is_tlm_pkt_port` 覆盖不到「模块是 `TlmUnit` 但端口非 `TlmUnitPacketPort*`」⇒ 该边**不进环检测也不进跨平面守卫**。实际落地形态 = **契约与实现共同收敛**：requirement（`## MODIFIED` 后）把义务拆为「**端口级类型判定**落在端点解析阶段 ⇒ 裸端口硬错误（**新增能力**）」＋「**模块级平面归属**复用 `classify_endpoint`」；实现侧对应 = 端点阶段 `dynamic_cast` 判端口 + `:1716`/`:1722` 的 `classify_endpoint` 判模块平面 ⇒ **原盲区已闭合（硬错误而非静默漏检）**。跨平面守卫（`src/core/module_factory.cc:1996`/`:1997`）**仍用** `is_tlm_pkt_port`，但其覆盖面已由端点阶段的端口级硬错误补齐 ⇒ 相对该条要求的「实现对齐」= **方式变更**（契约澄清 + 实现），**不是字面执行**。⚠️ 闭合范围限定：Decision 段「附带」条所述 **L1 裸端口**盲区已闭合（硬错误）；**exposed 侧由 Step 7c 混端守卫覆盖**（`src/core/module_factory.cc:1795-1804`），AC-8 的证据面 = L1。
  - **X.22 转 Accepted 的剩余门槛（更新）**：`C2 归档` ✅ 已达成；`V22-19` / `V22-19b` ✅ 本轮回填。剩余 = **json-assembly 归档**（覆盖 V22-1~V22-18 / V22-20~V22-23 中的 D1 部分 / D2 / D3b / D4 / D5 / D6 / B-3 / B-7 面）∧ **V22 判据全勾** ⇒ 本 ADR 仍 **Proposed**，⛔ 不因 C2 归档而转 Accepted。
- **2026-12-09 · PPR-18 方向裁定（判据文本不动；裁定 = 按规范改实现）**：
  - `criterion=PPR-18` / `original=两方向子图各含一环 ⇒ 分别报出两个环路径` / `effective=（**判据原文即为目标**，不改）` / `implementation=未满足 —— src/core/module_factory.cc:2065-2075 的 for (bucket : {&req_edges, &resp_edges}) 在**首个环命中即 fail_hard + return false** ⇒ resp 桶永不被检；已由 test/test_tlm_unit_directional_cycle.cc 的 DC-B9（4 实例 req/resp 双不相交环）实测坐实（stderr 含 req 环的 RqA/RqB，不含 resp 环的 RsC/RsD）` / `decision=①按规范改实现（⛔ 非收窄规范）：固定按 Request、Response 顺序，各取至多**一个**环 witness；两桶都检查后统一返回失败；fail_hard 只打印并置标志（src/core/module_factory.cc:744-751），可分别调用。⛔ 不要求枚举同一方向的全部环、⛔ 不要求跨环去重` / `report_format=[ModuleFactory] TlmUnit 装配期检测到环（Request）: RqA -> RqB -> RqA + [ModuleFactory] TlmUnit 装配期检测到环（Response）: RsC -> RsD -> RsC` / `checkbox=[ ]（pending —— 规范未满足）` / `owner=载体**待 planner 立项**（.rddf/improvement-suggestions.md 登记）+ 该 change 的 builder 负责改两桶报出逻辑**与**同步改写 DC-B9 的现状锁定断言` / `note=⛔ 无需 main spec 收窄；tlm-unit-assembly-cycle-detection 只要求「输出环路径」，不受影响`
  - ⚠️ 成本口径修正：本次取 ① 的理由是「**规范明确且实现成本很小**（每方向各一个 witness）」，⛔ 不是「首个环已足够」—— 后者支持 ②。
- **2026-12-10 · V22-18 / V22-21 作用域口径澄清（由 json-assembly 归档实测 + oracle 审查触发；⛔ 条目文本 / D1~D8 / 判据集合 / 实现均不改）**：
  - **背景**：`cpptlm-tlm-unit-json-assembly` 已归档（2026-12-10，14/14 AC PASS，`.rddf/reviews/cpptlm-tlm-unit-json-assembly-verify.md` §1 AC-11），其实施对 B-3（V22-18）/ B-7（V22-21）采用「按危害链收窄」的作用域。经 oracle 审查：**收窄方向成立**，但 V22-18/V22-21 的**字面全称表述**与各自「既有配置零新增报错（同批取证）」子句内部矛盾。本条澄清判据的**操作语义**。⚠️ **main spec 正文尚未同步**（见文末「待办」）⇒ 本 SU **不宣称归档门完全闭合**。
  - **V22-18（B-3）操作语义澄清**：
    - 字面「leaf 类型未注册 `ChStreamAdapterFactory` ⇒ 硬错误」未限定 leaf 宿主；危害链 R9 只在「TlmUnit 壳无链路却报成功」成立。⚠️ **F-10 的事实陈述（Step 7a 全局 `DPRINTF+continue`）不变**；本条收窄的是 **B-3 的义务范围**（按 R9 危害链），⛔ 不是推翻 F-10。
    - **裁定**：V22-18 的「leaf」SHALL 读作「由 `TlmUnit` 实例的 `internal_factory` **直接装配的本层** `ChStreamModuleBase` 实例」，即 `host_ != nullptr && dynamic_cast<TlmUnit*>(host_) != nullptr`。
    - `host_ == nullptr` 或宿主为非 `TlmUnit` 的 factory（含非 `TlmUnit` 嵌套容器）**维持既有 `DPRINTF + continue`**（零新增报错）。
    - ⚠️ **本条不是递归的整棵子树 adapter 完整性检查**；生产壳「恰好一个 leaf，否则钩子失败」守卫（requirement `tlm-unit-assembly-production-types`）**独立承担**「壳无链路不得成功」。
    - 证据：`test/test_tlm_unit_json_assembly.cc` 的 `[json-assembly][adapter]`（壳内 leaf 缺 adapter ⇒ 硬错误；顶层同类型 ⇒ 非硬错误）。
  - **V22-21（B-7）操作语义澄清**：
    - 字面「同一装配内跨层同名实例 ⇒ 硬错误」与子句「既有配置零新增报错」内部矛盾（本仓 GPU 集群惯例 = 兄弟子树重名 `cu0` / `compute0`；按字面实现实测打断 73 个既有用例，来源 = `.rddf/reviews/cpptlm-tlm-unit-json-assembly-verify.md` §1 AC-11 / 台账 `obj-tlm-unit-assembly.md` §11）。
    - **裁定**：跨层同名实例**本身不触发**硬错误；当任一 `group:` 连接的 src/dst 解析结果命中**本次装配收集的歧义名**时，装配 SHALL 硬错误；未被 `group:` 引用的兄弟子树同名 SHALL NOT 仅因同名而报错。
    - **操作口径（精确化；⛔ 不是新的全局唯一性承诺）**：① 每个 factory 使用**本次装配树**收集的歧义名，**不**以进程级全局注册表计数；② `group:` 的 src/dst resolve 结果命中歧义名即硬错误（现行实现位于 `exclude` 过滤前；若需改为 `exclude` 后，须另立判据，⛔ 不得让「命中」保持歧义）；③ **本条只关闭 R7（`group:` 跨壳错连）**，⛔ 不关闭 F-14 的跨装配残留 / 失败清理误摘 / 组表覆盖风险（F-14 全量修复另立载体）。
    - 证据：`test/test_tlm_unit_json_assembly.cc` 的 `[json-assembly][naming]`（`group:` 命中歧义名 ⇒ 硬错误；歧义名未被 `group:` 引用 ⇒ 不报错，兄弟子树重名惯例）。
  - **相邻契约不受影响（防误读为暗中放宽）**：本条「不建立实例名全局唯一」**不影响** D3 的 exposed external label 唯一性（`tlm-unit-connection-layering` 的独立唯一性判据）；允许兄弟子树同名**不影响** D5（parent 链用直接 `host_` 指针而非全局名字反查）。
  - **不变项**：V22-18 / V22-21 条目文本、变异要求（还原 Step 7a `DPRINTF+continue` ⇒ 必红 / `group:` 跨壳错连 ⇒ 硬错误）、既有配置零新增报错取证；D1~D8 正文；V22-1~V22-23 判据集合；Proposed 定位；U4 的「B-3/B-7 各自独立回滚」。
  - **关联**：`src/core/module_factory.cc`（Step 7a = B-3；Step 5.5 歧义登记 + Step 6 `group:` 用点拦截 = B-7）。
  - **优先级**：本条与 V22-18 / V22-21 的**字面表述**冲突时，**以本条为准**（同 `:291`/`:292` 体例）；字面全称 SHALL 仅作条目编号锚，操作语义以本「裁定」为准。
  - **V22-18 / V22-21 勾选状态**：待办 #1（main spec 正文 MODIFIED）**闭合后**方回填勾选；**闭合前 ⛔ 不得勾**（避免「实现已满足而正文仍冲突」的假绿）。
  - **⚠️ 待办（非 architect 写集 ⇒ 交接；在闭合前归档门（main spec ↔ ADR ↔ 实现三方一致）不成立）**：
    1. **main spec 正文同步**：`openspec/specs/tlm-unit-assembly-surface/spec.md:181` 的 requirement 正文仍为全称「同一装配内跨层同名实例 SHALL 为硬错误」（仅场景 `:185` 加了 `group:` 命中条件）⇒ **须由 planner / contract owner 走 delta spec `MODIFIED`** 改为点用点语义（「跨层同名本身不触发；`group:` resolve 命中本装配歧义名才硬错误；未被 `group:` 引用的兄弟子树同名不报错」）并补负例场景。`openspec/specs/**` 不在 architect 写集。⚠️ **scenario 不能撤销正文的全称 SHALL** ⇒ 仅写 ADR SU 不足以消除冲突。⚠️ **该义务当前无活载体** ⇒ 须由 planner **新建 change**（承载 delta spec MODIFIED）+ 在 `.rddf/improvement-suggestions.md` 登记（同本 ADR 2026-12-07 SU 的 SF-1 体例；实测 suggestions 现无该登记行）。**同批**把 `tlm-unit-leaf-adapter-registration` 正文 `:160` 的作用域一并写实（「TlmUnit leaf」= 直接装配的本层；嵌套非 TlmUnit 容器下的深层缺 adapter 由生产壳候选数守卫兜底为硬错误 ⇒ 若非正面冲突则显式登记「`:160` 无需改 + 该理由」）。
    2. **improvement AC-11 措辞同步**：`.rddf/improvements/cpptlm-tlm-unit-json-assembly.md` 的 AC-11 按本澄清的操作语义更新（`.rddf/improvements/**` 不在 architect 写集）。


- **2026-12-11 · V22 判据回填（收口载体 `cpptlm-tlm-unit-assembly-v22-closeout` 归档后；⛔ D1~D8 / 判据文本 / 判据集合 均不改；⛔ **Status 仍为 Proposed**）**：
  - **触发与前置闭合**：change `cpptlm-tlm-unit-assembly-v22-closeout` 已归档（2026-12-10；delta 合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md`，`~ 2 modified` / `+0 ~2 -0 →0`）⇒ 2026-12-10 SU 的「待办 #1（main spec 正文 MODIFIED）」**已闭合** ⇒ V22-18 / V22-21 解除「⛔ 不得勾」限制。**Verification 前言的「前瞻判据（不可执行）」属性同步解除**（V22-1/2/3/12 的 X.21 D2 前置已落地）。
  - **本次勾选 19 条**：V22-1 / 3 / 4 / 5 / 6 / 7 / 8 / 9 / 11 / 12 / 13 / 14 / 15 / 16 / 17 / 18 / 20 / 22 / 23（+ 此前已勾的 V22-19 / V22-19b ⇒ **24 条中 21 条已勾**）。**逐条证据（判据 → 证据命令 → 等级 → 限定）见 `.rddf/reviews/ADR-X.22.md` §2**。
  - **本次不勾 3 条**（三者的**未闭合性质不同**，不可混称「实现已被证伪」）：
    - **V22-10**（同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误；**变异去校验必红**）—— **取证缺口**：本次新增的 V22-14 正向用例**不是**本判据的 same-link 场景（首绑来源 = `on_assembled()` 的 shell-hook；拓扑内**无 L3 inline `connections`**）⇒ 只能证「**端口二次绑定**这一末端防线会拦住壳钩子冲突」，**不能**证「L3+L2 双写场景」已被取证；通用（非 Packet）平面亦仅有读码级守卫（`src/core/module_factory.cc:1250-1262`）⇒ 其**决定性变异未做**。⇒ 后续载体：真 same-link 取证 change（L3 inline + L2 exposed 双写拓扑，**两平面各覆盖** + 对**实际承重守卫**变异）。
    - **V22-21**（跨层同名 ⇒ `group:` 跨壳错连 ⇒ 硬错误）—— **① 契约语义缺口 + ② 实现缺口**：① 「SU 未定义候选集 ⇒ 属实现口径 ⇒ 判据已满足」是**循环论证**（候选集决定哪些错连被拒，属**契约语义**）⇒ 须先由 SU 定义**目标候选集 + 排除项**；② 当前实现**不满足**宽候选集 —— `collect()`（`src/core/module_factory.cc:828-841`）遇**同名模块**即 `continue` ⇒ **不递归其子树** ⇒ 该子树内的同名 leaf **不进入**歧义集（**实证**：两壳各含同名 leaf ⇒ 命中；两壳各含**同名模块**、其内各有同名 leaf ⇒ **不命中**）⇒ 与 main spec 现正文「候选集 = 装配树内全部实例名」**不符**。
    - **V22-2**（有 / 无 `params` 且**未准入**的两份拓扑 ⇒ 端口注册结果相同；**变异**：改为只在 `set_config` 注册 ⇒ 无 `params` 那份必红）—— **取证缺口**：唯一专测 `AC-1: 有 params / 无 params 的端口注册结果相同`（`test/test_tlm_unit_json_assembly.cc:792`）**先调 `register_param_admitted("ParamLeafUnit")`** ⇒ 两份拓扑**都已准入** ⇒ 判据要求的「**未准入**」拓扑**从未被装配**；且已准入类型即使无 `params` 也 `cfg_src = &kEmptyParams`（`module_factory.cc:515-517`）⇒ `set_config` **仍被调用** ⇒ 在该夹具下把端口注册移入 `set_config`，**两份拓扑仍都会注册** ⇒ 该用例对其 ⭐ 决定性变异**无判别力**。⇒ 后续载体：新增**未准入**夹具（端口集不依赖配置 ⇒ 不必准入）+ 「无 `params`」拓扑断言端口存在 + 「端口注册移入 `set_config`」变异必红。⚠️ main spec 同场景（`tlm-unit-assembly-surface/spec.md` 的「有 params 与无 params 注册结果相同」）**同样带「未准入」限定** ⇒ 契约侧同源未取证。
  - **⚠️ 因本次回填而**新发现**的 main spec 假契约（须修）**：main spec `openspec/specs/tlm-unit-assembly-surface/spec.md` 的 requirement 正文 **`:181`**（「…命中**本次装配**收集的歧义名（同名**实例名**出现于不同来源：顶层 / 不同直属子树根）时，装配 SHALL 硬错误」）+ scenario「歧义名集合口径」的 **`:195`**（「装配树内某一实例名出现于**不同来源**…；**候选集含模块实例名与对象实例名**」）+ **`:196`**（「该名 SHALL 被登记为歧义…」）**合起来蕴含**「装配树内的同名实例（含同名模块的子树内实例）SHALL 被登记为歧义」⇒ 而实现的 `collect()`（`src/core/module_factory.cc:830-837`）在遇**同名模块**时 `continue` ⇒ **该模块的子树不参与收集** ⇒ 其内同名 leaf **不进入**歧义集 ⇒ **正文强于实现** ⇒ 属假契约（**本次归档即引入 ⇒ 须修**）。⚠️ **引用纠正**：本条初稿曾把该处正文写作「候选集 = 装配树内**全部实例名**（含模块实例名）」⇒ 该措辞**只存在于归档 change 的 `design.md:80`**，**不在 main spec**（`:195` 的实际措辞为「候选集**含**模块实例名与对象实例名」）⇒ 检索 main spec 会 0 命中 ⇒ 已按 `:181` / `:195` / `:196` 三句原文改引（**结论与处置不变**）。⚠️ **合并后文本的「候选集」范围介于「装配树内全集」与「实现实际收集到的」之间** ⇒ **正是下一轮 architect SU 须择一的点**。**处置三要素**：
    - **目标态（待定，由 architect 在下一轮 SU 择定）**：候选集应由**设计**定义（装配树内的**实例名全集**，同名模块**不阻断**其子树收集），而非由实现的「同名即剪枝」现状反推。
    - **两条备选**：**(a) 宽契约 + 修剪枝**（**requirement 正文 `:181` 的候选集口径**保留「装配树内全集」含义 ⇒ 实现须改为同名模块**不剪枝**、并补 `exclude` 顺序用例 ⇒ 改动面 = `collect()` 一处 + 2 用例）· **(b) 窄契约 + 收窄正文**（**`:181` / `:195`** 收窄为「**本次装配树实际收集到的**歧义名（同名模块出现时其子树不再递归）」⇒ 零实现改动，但把实现缺口写进契约）。⇒ **本轮不择一**（择一属架构决策，须先有候选集 SU）。
    - **⚠️ 该义务当前无活载体**（本 ADR 2026-12-07 SU 的 **SF-1 体例**：「义务无活载体 ⇒ 静默失效」）⇒ 须由 **planner 新建 change**（承载 delta spec MODIFIED + 实现/测试）**并在 `.rddf/improvement-suggestions.md` 登记**（SF-1 体例）⇒ `.rddf/improvement-suggestions.md` 实测**无**「ADR-X.22 F-14 / 假契约 / 候选集 / V22-10」任一登记行。⚠️ `openspec/specs/**` 不在 architect 写集 ⇒ **交 builder / planner**。
  - **⚠️ 指针更正 + 载体具名（SF-2）**：上条与交接包初稿把同名残留归「`ADR-X.23` F-14」⇒ **误引**（`ADR-X.23` 的 F-14 是 `EventQueue`/`TickEvent` 泄漏；且台账 `obj-tlm-unit-assembly.md:158` 里唯一的「F-14」载体 `cpptlm-eventqueue-tickevent-ownership` **正是这一条** ⇒ 同名撞车）⇒ 正确载体 = **`ADR-X.22` 的 F-14**（`ModuleGroup` 全局 instance 表按名覆盖；B-7 决策自身即以 F-14 为根因，见 `:144`）⇒ **该载体在台账/建议登记中亦不存在** ⇒ 建议**具名载体** `cpptlm-module-group-instance-registry-fix`（承接：组表覆盖风险 + 剪枝缺口 + R7 残余）⇒ **当前无活载体 ⇒ 须 planner 立项登记**。交接包已更正（commit `c96247bf`）；main spec 同款指针待同批 delta 一并修正。
  - **⚠️ 落序守卫（新增）**：main spec 的收窄 delta **不得先于 architect 的候选集 SU 落地** —— 否则再次出现「契约先定 / 实现后追」或反向「实现先定 / 契约照抄」；且 V22-10 沿用本轮已立的**时序倒置不倒填**纪律。
  - **残留登记（不改判据文本）**：
    - **R7 部分闭合**：按 2026-12-10 SU 操作口径③「本条只关闭 R7，⛔ 不关闭 F-14 的跨装配残留 / 失败清理误摘 / **组表覆盖风险**（F-14 全量修复另立载体）」⇒ 「同一子树根下的同名兄弟」形态**正属** F-14 的组表覆盖风险面 ⇒ **无需新 SU、无需新 ADR 级载体** ⇒ 归上述**具名载体**（当前无活载体 ⇒ 须 planner 立项登记）。⛔ 回填措辞**不得**写「R7 完全闭合」。
    - **PPR-18 两桶报出**（两方向子图各含一环 ⇒ SHALL **分别**报出）：实现仍在首个环 `fail_hard` 后 `return false`（`src/core/module_factory.cc:2314-2323`）⇒ 第二桶的环**永不报出** ⇒ main spec `openspec/specs/tlm-unit-packet-plane/spec.md` 的 PPR-18 场景**当前未满足**。**归属裁定**：该场景落在 **X.21 的 capability**（`tlm-unit-packet-plane`）⇒ 阻塞 **X.21** 的 Accepted；**V22-19b 的判据面是「同一方向子图内」**（本 ADR 判据文本未要求两桶分别报出）⇒ **V22-19b 的已勾状态不被推翻** ⇒ 本 ADR 不因 PPR-18 而挂起。
    - **⚠️ NIT-1 · main spec 存在另一条**未取证**的 SHALL**：`openspec/specs/tlm-unit-assembly-surface/spec.md:65`（`tlm-unit-connection-layering`）「同一条 link SHALL NOT 同时出现在 L3 与『L2 + 外层 connections』；违例 SHALL 硬错误」= **V22-10 的契约** ⇒ V22-10 未取证 ⇒ 该 SHALL **无证据支撑**（性质 = 「未取证」，不同于 V22-21 的「强于实现」）⇒ 与 V22-10 取证 change 同批闭合或显式标注未取证状态。
    - **`group:` 命中顺序（`exclude` 前）无判别力载体**：main spec 正文含该 SHALL，但现有 `[naming]` 用例**均不带 `exclude`** ⇒ 实现漂移不会被任何用例抓到 ⇒ 补测归入 B-7 修复 change。
    - **V22-2 专测夹具顺序依赖（既有缺陷，非本次引入）**：该用例**不调用** `ensure_registered()` ⇒ 单独跑 `[port-decl]` **红**、套件内绿 ⇒ ⚠️ **补这一行只解决夹具顺序，不解决「未准入」场景缺失与「变异不红」** ⇒ 两条 follow-up 须分别登记。
    - **V22-23 的「变异去 `set_host` 必红」无专测**（审计 §3.1 记为**手工验证**）⇒ 与 V22-10 同口径登记（行为回归绿已取证；决定性变异无专测载体）。
  - **⚠️ 时序倒置（如实登记）**：V22-10 的 architect 等价性确认在交接包与 improvement 中被写为「**归档前置**」⇒ **实际是先归档、后裁定**（本条 SU 即该裁定的落点）⇒ **不得**把该确认倒填为「归档前已确认」。本次结论是**不勾**，故不产生「前置条件被事后补票」的后果；但该表述错误**须**在 follow-up 的 improvement 文本中更正。
  - **AC-2 判据形式（architect 不单方面降判据）**：improvement AC-2 字面要求「`openspec validate --specs --strict` = valid」⇒ **本仓不可满足** —— 全仓 **94 passed / 58 failed**，且 58 项**全部为 WARNING（0 error）**：46 条「Purpose 占位」+ 72 条「Requirement 过长」⇒ 与本 change 无关的既有治理债。⇒ 由 **planner / AC owner** 出具 post-hoc waiver（建议形式：① 旧全称句 0 命中 ② change 级 strict validation 有效 ③ 归档前后**规范化 issue 集合逐项相等**（非仅比计数；须附**可归档的基线快照文件**））；另建议优先以小 change 把**本 spec 自身的 Purpose 占位**改成真 Purpose ⇒ 本 spec 自身 strict-valid（比长期豁免更干净）。
  - **责任划分（本轮起）**：① **architect（下一轮 SU）** —— 定义候选集**目标态 + 排除项**，并在「宽契约 + 修剪枝」/「窄契约 + 收窄正文」中**择一**（V22-21 的真正前置）；② **planner** —— 为「main spec 收窄 + F-14 指针更正 + V22-10 取证 + V22-2 未准入夹具与变异 + V22-21 实现/测试 + AC-2 waiver + 具名载体立项」**新建 change 并在 `.rddf/improvement-suggestions.md` 登记**（SF-1 体例）；③ **builder** —— 同批 change 内实现/测试（含 `exclude` 顺序用例、V22-2 夹具、V22-23 变异载体）。
  - **Status（2026-12-11 时点 · 供索引抽取的 `Status:` 前缀已移除，避免机械闸误取词表末词）**：本 ADR **仍为 Proposed** —— 「V22 判据全勾」未达成（**V22-10 / V22-21 / V22-2** 未勾；📌 该未勾清单已由 2026-12-13 SU supersede）⇒ **不转 Accepted**。剩余门槛 = ① V22-10 取证（两平面）② V22-21 候选集 SU → 实现/测试 ③ V22-2 未准入夹具 + 决定性变异 ④ main spec 假契约与 F-14 指针的 delta 修正（须有活载体）⑤ AC-2 waiver ⑥ 具名载体立项。
  - **关联**：change `cpptlm-tlm-unit-assembly-v22-closeout`（2026-12-10 归档）· 交接包 `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md` · 审稿报告 `.rddf/reviews/ADR-X.22.md`（§2 证据表 / §3 oracle 复核 / §4 critic 处置）· 证据审计 `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`。

- **2026-12-11 · 候选集口径裁定 SU（V22-21 的契约语义前置；⛔ 本条不改 D1~D8 正文、不改 V22 判据文本、不勾 V22-21、不转 Accepted）**：
  - **缺口**：候选集口径在三处措辞间未收敛（main spec「候选集含模块实例名与对象实例名」/ closeout improvement 的「仅对象·叶名」/ 本 ADR `:344` 的「实例名全集 + 同名模块不阻断子树收集」），且实现侧 `collect()`（`src/core/module_factory.cc:816-847`）遇同名即 `continue` ⇒ **同名模块的子树不参与收集** ⇒ main spec 的「装配树内某一实例名…」**强于实现**（假契约）。⇒ 推导、证据与审稿过程见 `.rddf/reviews/ADR-X.22.md`「六」~「九」。
  - **裁决一（口径的实质分解 = K 轴 × T 轴，⛔ 不是三选一）**：
    - **K 轴（候选资格）= K1「单一符号命名空间」**：候选名 = 装配子树内任一工厂条目的**实例名**，**不区分动态类型**。**设计理由**：`group:` 的成员首先是**实例标识符**，其歧义性发生在端口类型与动态类型解析**之前**；配置 schema **未**建立「模块名」与「叶名」两个命名空间 ⇒ 同一名字在适用范围内指向不同来源 ⇒ 属**同一类**解析歧义；**是否有子节点只决定是否需要继续遍历，不决定该名字是否具备候选资格**。
    - ⛔ **不采 K2**（模块名仅作 root、不作候选）：其唯一依据「与实现同真」是**循环论证**（与 `:344`「不得由实现现状反推契约」相斥）；且「模块实例 vs 对象/叶实例」**不是稳定类型分类**（`TlmUnit` 继承 `SimModule`；测试夹具 `LeafUnitProbe` / `ShellUnitProbe` **同为** `TlmUnit`）⇒ K2 无稳定判据，至多是兼容性收窄，**不构成语义更安全的替代**。⇒ **K2 在本条明文作废**（closeout improvement `:79` 的该句由 planner **末尾追加事后澄清块**，⛔ 不改写历史）。
    - **T 轴（遍历完整性）= T1「同名不阻断子树遍历」**：每次遇到同名实例**仍遍历其子树**；`dynamic_cast<SimModule*>` 只控制**是否继续遍历**，不控制候选资格。**回退形态命名 = K1+T0**（保留模块名候选，但同名模块阻断其子树遍历）—— ⛔ 不得含混写成「K2」或「窄契约」（K 轴与 T 轴正交）。
  - **裁决二（候选集的集合语义 —— ⛔ 不描述 `owner_of` 实现，只定义集合）**：
    - **装配范围** = 当前 factory `F` 的本层实例 + 其后代 internal factory 实例构成的**有限所有权子树**。
    - **来源**只有两类：`LOCAL(F)`；`ROOT(r)` = **`r` 的后代实例（不含 `r` 自身）**，其中 `r` = `F` 的某个直属 `SimModule`（**含** `TlmUnit` 派生），`r` 的整棵后代子树共享同一 root；**`r` 自身的实例名归 `LOCAL(F)`**。⚠️ 「子树含自身」的常规读法会让每个直属模块名**恒为歧义** ⇒ 与「既有配置零新增报错」及下述 perspective 效果**自相矛盾** ⇒ 本定义写死。
    - **候选名** = 子树内任一工厂条目的实例名（不区分动态类型；顶层模块**同时**登记在 `module_instances` 与 `object_instances` ⇒ 其名**天然**为候选）。
    - **歧义名** = 同一名字对应 **≥2 个不同来源**；**同一来源**下出现多次**不**新增歧义。
    - **判定点**：`group:` 的 src/dst **resolve 结果按「实例名部分」**命中歧义集 ⇒ 硬错误；判定在 **`exclude` 过滤之前**；wildcard 展开后的名字同样检查。（dotted 成员按实例名部分命中 = **新增语义**（现实现按完整字符串比较）⇒ 属 delta 范围，见「裁决八」。）
    - **perspective 效果（显式）**：同一组物理重名，在**内层 factory** 与**外层 factory** 的判定**可以不同**（各自直属 root 不同）⇒ 本条**不**建立实例名全局唯一性（与 main spec `:196` 一致）。
    - **遍历防护**：合法装配由 `unique_ptr` 所有权构成**有限树** ⇒ 期望 `O(N)`、递归栈 `O(depth)`；⛔ **不得**引入「按名 visited」（会合并同名不同对象并重造剪枝缺口）；⛔ **不得**把「全局按指针 visited」写入契约（DAG 会漏掉第二条来源路径 ⇒ 隐藏跨来源歧义）；共享所有权 / 包含环属**非法输入**（见「裁决五」第四类），防御性保护**只能**用「当前递归栈上的指针集合」检测回边并**报错**，⛔ 不得静默跳过。
  - **裁决三（收益表述收窄；⛔ 不声称未证事实）**：
    - 本条收益 = **禁止在当前装配子树内用 `group:` 引用具有多个来源的实例名，因为目标标识不确定**。
    - ⛔ **不再**声称「移除 guard 会产生跨壳错连」：`ModuleGroup::resolve()` 返回**字符串**、不取实例指针（字面成员原样加入；wildcard 只取名字），Step 6 随后在**当前 factory 的局部**表中查找 ⇒ 「全局表按名覆盖 ⇒ 连到另一棵子树」**不能**由现有实现直接推出；既有正例亦只证明**专属 guard 触发**（其 `dst` 可能独立触发 PPR-15）。
    - ⇒ **`R7` 仍为「部分闭合」**（与 `:350` 对齐）；**`R7` 缓解列（`:193`）的读法以本条为准**（同 `:329` 体例）：本条关闭的是「**歧义引用**」面；「**跨壳错连**」面**未关闭且未证实**。
    - **counterfactual witness**（「去掉 guard ⇒ 产生错误绑定」）登记为**限期调查项**，⛔ **不**作为本条的必能构造前提；结果如实记为「错误绑定 / no-op / PPR-15 / 其他」四选一 ⇒ 承接方见「裁决八」。
  - **裁决四（`host_ == nullptr` 条款 = 删除，⛔ 不收窄）**：
    - main spec `:181` 中该句属 **B-3 / V22-18** 的 adapter 检查语义（`:318`），**不在** V22-21 的操作语义段（`:321-325`）⇒ 在 B-7 requirement 内属**误置**（第三处假契约）。
    - 删除**不改实现行为**：现有歧义判定**无 `host_` 门控**（`src/core/module_factory.cc:816-847`）⇒ 对顶层 factory 与非 `TlmUnit` 宿主**本就执行**。
    - ⛔ **不**改为「仅适用 `TlmUnit` 宿主 / `host_ == nullptr`」：那会**撤销**非 `TlmUnit` 容器的既有防线（`CpuCluster : SimModule` 等真实形态），且与顶层正例（`test/test_tlm_unit_json_assembly.cc:611-629`，`run_factory` 的 factory `host_` 默认 null）**矛盾**。
    - ⚠️ B-3 自身的 `host_` 条款**不在本条范围**，⛔ 不得顺手修改（main spec `:160` 仍自带该句 ⇒ 语义不被误删）。
  - **裁决五（排除项表 · 五类；每行含「形态 / 是否进入候选集 / 是否触发硬错误 / 依据句 / 载体 + 验收条目」）**：

    | 类别 | 形态 | 进入候选集 | 触发硬错误 | 载体 / 验收条目 |
    |---|---|---|---|---|
    | ① **本条规范拒绝** | 不同来源的同名实例被 `group:` 命中（含 wildcard 展开名；dotted 成员按实例名部分命中） | 是 | 是 | 本条；专属消息用例 + 变异（见「裁决六」T1/T2/T3/T4/T5/T8/T9） |
    | ② **本条明确允许** | 同一来源下的重名**本身**；未被 `group:` 引用的兄弟子树同名 | 是（登记歧义的前提是来源不同） | 否 | 本条；零新增报错用例（T6）；⛔ **不得**表述为「保证不会错连」 |
    | ③ **合法但不保证** | 跨 factory 的组定义 / 实例残留；跨装配残留；组表与实例表按名覆盖；失败路径的清理残留 | ⛔ 不在本条范围 | ⛔ 不保证 | `ADR-X.22` F-14 具名载体 `cpptlm-module-group-instance-registry-fix`；⛔ 该载体**立项前不得称已有活载体**（SF-1 体例） |
    | ④ **非法 / 未定义输入** | 同层重名（`object_instances[name]` 与 `module_instances[name]` 不同步 ⇒ 旧 module 析构后 `module_instances[name]` 留**悬垂 raw 指针**，`src/core/module_factory.cc:455-466`）；共享所有权；包含环 | ⛔ 不适用 | ⛔ 不适用 | **独立的配置 / 所有权校验缺口**（`validateConfig`（`src/core/module_factory_validate.cc:200`）**不查**名字唯一性）；⛔ 不得写「后者覆盖前者」或「visited 去重」来合法化 |
    | ⑤ **正交解析问题** | ⑤a **dotted `group:` 成员**（`dup.pkt_out`） | 按**实例名部分**命中 | 是 | **本条**（见「裁决二」判定点 + T9）；只改 guard 比较口径，⛔ 不改 `ModuleGroup` 全局解析机制 |
    | ⑤ **正交解析问题** | ⑤b **未注册的字面成员**（`resolve()` 不查实例表 ⇒ 原样返回字符串） | 不适用（无实例 ⇒ 无歧义判定对象） | ⛔ 不由本条产生 | 既有 Step 6 行为（PPR-15 等）；**不由本条规范**，另立载体 |
    | ⑤ **正交解析问题** | ⑤c **组名覆盖**（同名组在全局组表按名覆盖） | 不适用 | ⛔ 不由本条产生 | F-14 组表覆盖面（③ 类）；**不由本条规范** |
  - **裁决六（验收矩阵 —— 判别力优先；⛔ 不断言 `ok == false` 而不断言**专属消息**）**：

    | ID | 夹具（JSON 黑盒） | 期望 | 判别力要求 |
    |---|---|---|---|
    | **T1** | 两壳各含同名模块 `m`，其内各有同名 leaf `dup`；`groups:{dups:["dup"]}`；连接 `group:dups` | 硬错误 + stderr 含**专属消息** + `dup` | 专属消息断言排除 PPR-15 假绿；**修复前** `dup` 不入候选集（同名模块被剪枝） |
    | **T2** | 同 T1 但**三层**嵌套（同名模块 → 同名模块 → leaf） | 同 T1 | 覆盖到 leaf；⛔ 不得与 T1 同义重复 |
    | **T3** | 同一 root 下两个分支各含同名模块 `m`；`y` **只**存在于「旧实现会剪掉的那一次同名模块」的子树内；另一顶层含 `y` | 硬错误（`y` 跨来源） | `y` 若已被第一个同名模块暴露 ⇒ 本例**无判别力** ⇒ 夹具须重设计 |
    | **T4** | 两壳各含同名**模块** `m`；`groups:{ms:["m"]}` | 硬错误（K1：模块名也是候选） | 专属消息 |
    | **T5** | 顶层模块 `x` + 某壳内 leaf `x`；`group:x` | 硬错误（module ↔ 非模块对象同名） | 专属消息 |
    | **T6** | T1 拓扑但**无** `group:`；及「有 `group:` 但成员为无关唯一名」 | 成功（rc=0，无专属消息） | 正控：歧义集扩大**本身**不报错 |
    | **T7** | T1 + 连接内 `exclude:["dup"]` | 仍硬错误 | 钉住「判定在 `exclude` 前」；`exclude` 用例**已存在**（`test/test_tlm_unit_json_assembly.cc:1183-1204`）⇒ 本条只确认其**设计理由**（「`exclude` 选择连接成员，不能豁免非法歧义引用」），**不重复交办**；⚠️ 该用例现标题 / tag 写作 `V22-10` ⇒ 实施时**改到 B-7 / V22-21 面** ⇒ **同批更正**已入库证据报告中的用例计数与过滤口径 |
    | **T8** | T1 + `group:` 成员为 wildcard（`"d*"`）；另测字面成员 | 硬错误 | wildcard 展开后的名字同样检查；须**隔离进程级注册表状态** |
    | **T9** | dotted 成员 `dup.pkt_out` | 按**实例名部分**命中 ⇒ 硬错误 | 钉住「裁决二」判定点；Step 6 本就支持 dotted 语法 ⇒ 只改 guard 比较口径 |
    | **T10** | perspective：同一组物理重名，内层连接与外层连接各按**自己直属 root** 判定 | 两者结论可不同（内层不歧义、外层歧义） | 防止把 per-factory 误读为全局唯一性 |
    | **T11** | 声明顺序反转 / 同一拓扑跑两次 | 错误名集合一致 | 排除遍历顺序依赖 |
    | **T12** | **决定性变异**：① 全量恢复 `collect()` 的 `continue` ⇒ **T1 / T2 / T3 全红**；② 半修版（「仅对同来源保留 `continue`」）⇒ **仅 T3 红**（T1 的碰撞是**不同来源**、T2 的第三层是**同来源** ⇒ 二者本就不判该半修版） | 见左 | T1 / T2 只判「全量剪枝」这一变异；⚠️ 半修版期望为**推演**（未经实测）⇒ builder **以实测为准**，实测不同则按实测改写并回报 architect |
    | **T13** | **零回归 = 前后 pass 集合差集**：覆盖 `grep -l '"group:' configs/*.json examples/**/*.json` 的**全部命中**（architect 实测 7 份）+ `[json-assembly]` + module-group + SimModule / GPU 层次测试 + 运行时生成拓扑 | 差集**为空** | 完备性以**命令取**（⛔ 不以人工列举为判据）；⚠️ `configs/library_gpu_demo.json`（无 `group:` 且连接为空）**不得**充当「group 零新增报错」的核心证据（可作崩溃 / 性能回归） |
    | **T14** | 每个新用例**单跑** + **随套件跑** | 两者一致 | 排除 `ModuleGroup` 全局状态造成的顺序依赖 |
    | **T15** | **退化读法验证**：顶层模块名被 `group:` 引用（`group:` 成员 = 某直属模块名） | 正确读法**不**误判（`ROOT(r)` 不含 `r` 自身 ⇒ 该名归 `LOCAL(F)`） | 钉住「裁决二」的来源定义（防止「子树含自身」退化读法让每个顶层模块名恒为歧义） |
    | **T16** | **文本 / 工件**：① main spec `grep "ADR-X.23.*F-14"` ⇒ **0 命中**，且**正向**断言替换为 `ADR-X.22` F-14 + `cpptlm-module-group-instance-registry-fix`；② `host_` 句删除且 main spec `:160` 仍自带 B-3 面该句；③ closeout improvement `:79` **末尾追加**事后澄清块（⛔ 不改写历史）；④ ③ 的「条件式范围」改为**确定包含剪枝修复**；⑤ delta 落地后 `grep -n "候选集" openspec/specs/tlm-unit-assembly-surface/spec.md` **逐处**确认 `:181`/`:195`/`:196` 三句仍蕴含「装配树内全集」 | 全部满足 | 本条 ⛔ 不改这些文件（写集外）⇒ 只登记交办；⑥ **change 的 AC 由本矩阵单向派生**，矩阵不随 change 漂移 |
  - **裁决七（落地顺序、权责与回滚）**：
    1. 本条**直接裁定目标态 = K1 + T1**（不再设「自动回落」分支）。原型实测决定「**能否按该目标落地**」，**不**决定「语义是什么」。
    2. 若去剪枝原型实测出现**新增报错** ⇒ **停止实现与 main-spec delta**，V22-21 **保持未勾**，由 architect **追加新 SU** 重新裁定（选项：经批准迁移配置 / 保持目标但分阶段落地 / 改为 K1+T0）；⛔ builder **不得**因测试结果自动改写裁定（该动作会绕过 `:348` 的落序守卫）；⛔ ① `cpptlm-tlm-unit-b7-ambiguity-candidate-set` AC-4 的「退回分支 B」触发条件**被本条覆盖** ⇒ 改为「停止实现 + 追加新 SU」。
    3. **main-spec 的修正 delta 不得先于本条落地**（`:348`）；实现与 delta **同批**落地，⛔ 不得分开先后漂移。
    4. **载体归属**：去剪枝的**实现**由**新载体**承担 ⇒ ⛔ ①（明文不承担最终实现）与 ② `cpptlm-tlm-unit-v22-evidence-backfill`（明文零实现改动）**均不承接**；③ `cpptlm-tlm-unit-v22-residual-governance` 的范围随之从「条件式」改为**确定包含剪枝修复**（登记与分工由 planner 写）。
    5. **回滚单元 = T1 实现 + main-spec delta 同批**；delta **归档后不可单元 revert** ⇒ 回滚路径 = **另立修正 change**（改窄正文 + 还原 `collect()`）；本条不新增独立回滚路径（`:199-208` 的 U1~U4 仍适用）。
  - **裁决八（交办清单 —— 本条不执行，只登记）**：

    | 承接方 | 事项 | 载体 / 位置 |
    |---|---|---|
    | **planner** | ① 新建「去剪枝实现 + main-spec delta」的 change（⛔ 不占用 ① ② 的既有 AC）· ② 把 ③ 的「条件式范围」改为确定含剪枝修复 · ③ closeout improvement `:79` **末尾追加**事后澄清块（K2 作废 / superseded）· ④ 立项并登记 `cpptlm-module-group-instance-registry-fix` · ⑤ 回落 ② 的 AC-1② 行号更正（通用平面承重守卫 = `:2170-2174`，非 `:1250-1262`）· ⑥ 修正 `improvement-suggestions.md` 中 ② 的状态列 · ⑦ **改写 ① 的 AC-4 触发条件**为「停止实现 + 追加新 SU」（见「裁决七」②） | `.rddf/improvements/**` · `openspec/changes/**` |
    | **planner**（delta 范围） | main-spec delta **必须显式含**四条语义：① **K1 精确化**（候选集 = 装配树内全部实例名，**含模块实例名**，且**同名不阻断子树收集**）· ② **删除 `host_` 句**（B-7 requirement 内）· ③ **F-14 指针正向替换**为 `ADR-X.22` F-14 + 具名载体 · ④ **dotted `group:` 成员按实例名部分命中**（现实现按完整字符串比较 ⇒ **新增语义**，不写进 delta 则 T9 的语义只留在本 ADR ⇒ 契约/实现漂移复发） | 新 change 的 delta spec |
    | **builder** | 去剪枝实现 + T1~T15 判别用例 + 决定性变异（T12 的两个变体）· T7 用例标题/tag 由 `V22-10` 改到 B-7 / V22-21 面 ⇒ **同批更正**已入库证据报告（`cpptlm-tlm-unit-v22-evidence-backfill-verify.md` + `-handoff.md`）中的用例计数与过滤口径 | 新 change |
    | **builder** | **counterfactual witness 限期调查**（「去掉 guard ⇒ 产生错误绑定」）⇒ 结果如实记为「错误绑定 / no-op / PPR-15 / 其他」四选一，**⛔ 不得**为凑结论而改写四选一 | 新 change 的 `design.md` + `.rddf/reviews/<change>-handoff.md`（**记录位置**） |
    | **architect** | 本条落地且判别测试齐备后**才**回填 V22-21（并保留「R7 部分闭合 / 跨壳错连未被证实」限定）；⛔ 本条不勾 V22-21、不转 Accepted | `docs/adr/ADR-X.22…` |
  - **本条的边界（⛔ 不做）**：不改 `group:` 全局解析机制 · 不改 `exclude` 判定顺序 · 不修 F-14 全量（组表覆盖 / 跨装配残留 / 失败清理误摘）· 不做 AC-2 waiver · 不改 requirement 标题 · 不加全局唯一性 SHALL · 不改 D1~D8 正文与 V22 判据文本 · 不勾 V22-21 · 不转 Accepted（`:355-359` 其余门槛原样保留）。

- ### 2026-12-12 · 验收矩阵口径修正 SU（实施期实测 ⇒ T3 改判别力载体为正控 + T12 同步）

> **触发**：builder 实施 A（去剪枝实现 + delta）时实测发现 SU「裁决六」的 **T3 条目**其判别力方向错位 ⇒ 本条**追加**修正验收矩阵的口径与归属。
> ⛔ **不改** K1 / T1 决策 · ⛔ **不改** harm 表述 · ⛔ **不改** 排除项的其余四类 · ⛔ **不改** V22 判据文本 · ⛔ **不勾** V22-21 · ⛔ **不转** Accepted。
> ⚠️ **不改写**上方 2026-12-11 SU 条（append-only）；本条以「取代其验收矩阵相关单元格」的方式生效 ⇒ 冲突处以本条为准（同 `:329` 体例）。

#### 6.1 T3 由「判别力载体」改为「**正控 / 契约守卫**」（含断言加固）

| 项 | 2026-12-11 原文本 | 本条修正后 |
|---|---|---|
| 性质 | 判别力载体（期望修复前红、修复后绿） | **正控 / 契约守卫**（修复前后**皆绿**） |
| 夹具 | 同一 root 下两个分支各含同名模块 `m`；`y` **只**存在于「旧实现会剪掉的那一次同名模块」的子树内；**另一顶层含 `y`** | 同一 root 下两个分支各含同名模块 `m`；`group:` 引用**同名模块自身** `m`；⛔ **不得**再放「另一来源的同名实例」 |
| 断言 | 硬错误 + 专属消息 + 名字 | **装配成功（`r.ok == true`）** 且 stderr **不含** B-7 专属消息（同一来源的重名**即使被 `group:` 引用也不登记为歧义** —— main spec `:196`） |
| 承载 | — | 「同名模块的子树内容不丢」这一缺点的判别力载体 = **T1**（不同 root）+ **T2**（同来源嵌套） |

**⚠️ 为什么原 T3 无判别力（实测）**：`collect()` 的剪枝是**逐层**发生的 ⇒ 被剪掉的是「**第二个遇到的**同名模块」⇒ 它的**整个子树内容丢失**（该子树内的名字连 `owner_of` 都进不去）⇒ 于是「`y` 只存在于被剪的那一侧、另一顶层另有一份 `y`」的构造里，`y` 的来源判定结果与原 T3 的期望**相反** ⇒ 原 T3 **无法**区分修复前后。
**⚠️ 为什么夹具必须去掉「另一来源的同名」**：一旦存在跨来源同名，该名**按 K1 本就该**歧义 ⇒ 与正控断言（「不构成歧义」）**直接矛盾**。
**⚠️ 夹具的连接不要求实际绑定**：新 T3 的 `group:` 成员 `m` 是**嵌套实例**（非本层）⇒ `src/core/module_factory.cc:1168-1179` 的本层表查不到 ⇒ 走 `:1271-1272` 的 `DPRINTF("[WARN] Source port not found")`（**非**硬错误）⇒ 本用例只断言「**同来源同名不被登记为歧义**」，⛔ **不要求连接实际绑定**。
**⚠️ 实施约束**：dst 端**不得**命中 TlmUnit 端点 ⇒ 否则 `:1170-1175` / `:1231-1235` 的 **PPR-15** 会先硬错误 ⇒ `r.ok == true` 永不可满足 ⇒ 若触发 ⇒ **改 dst 端点**，⛔ 不得删 `r.ok` 断言。
**⚠️ 断言加固（防假绿）**：原草案只断言「stderr 不含专属消息」⇒ 其它硬错误导致失败时仍可能绿 ⇒ 最低断言 = **`r.ok == true`** + stderr 不含专属消息；**夹具若产生其它硬错误 ⇒ 修夹具，⛔ 不得**靠省略 `r.ok` 放行。
**⚠️ 判别力归属的闭环**：**T4 与 T3 使用「仅来源关系不同、其余相同」的 `group:m` 夹具** ⇒ T4（不同 root）**必触发 B-7 专属硬错误**（消息模板 `src/core/module_factory.cc:1074` / `:1097`）/ T3（同一 root）**必装配成功**（rc=0 且 stderr 无该专属消息）⇒ 二者构成**成对**判别 ⇒ 若实现把同来源也误登记为歧义 ⇒ T3 **必红**（用例失败）⇒ 正控不再是空转。
**⚠️ 被拒方案与拒绝理由（落纸）**：把 T3 **重设计**为「同 root 的判别载体」被**否决** —— 该形态的剪枝在**硬错误通道上不可观测**（被剪子树内的名字若只存在于该子树 ⇒ 单来源 ⇒ 修复前后都不歧义；若同时存在于别处 ⇒ 剪不断歧义）⇒ **不存在确定性判别夹具** ⇒ 降级为正控**不损失任何变异覆盖**。

#### 6.2 T12（决定性变异）同步修正 —— 变体与承载归属

| 变异 | **T1** | **T2** | **T3** | **T9** | 承载的缺口 |
|---|---|---|---|---|---|
| ① **全量恢复** `collect()` 的同名 `continue` | 🔴 红 | 🔴 红 | 🟢 绿（正控） | 🔴 红 | T1 ⇒ 不同 root 全量剪枝 · T9 ⇒ 判定点按实例名部分 |
| ② **仅对同来源**保留 `continue`（半修版） | 🟢 绿 | 🔴 **红** | 🟢 绿 | 🟢 绿 | **T2** = 同来源嵌套剪枝 |
| ③ **判定点回退**为完整字符串比较（`collect` 保持不剪枝） | 🟢 绿 | 🟢 绿 | 🟢 绿 | 🔴 红 | **T9** = dotted 成员按实例名部分 |

⚠️ ② 的期望**已被实测推翻**（原写「仅 T3 红」）⇒ 以本表为准 ⇒ 前次 critic 对该行的接受（`.rddf/reviews/ADR-X.22.md`「SF2」）同步作废。

#### 6.3 判别力归属表（**缺口 / 载体 / 对应变异**）

> **⚠️ 覆盖面净增不减（非削弱验收）**：降级后的 T3 覆盖的是 main spec `:196`「同一子树根下的同名兄弟 SHALL NOT 视为歧义」这条**此前无载体**的条款 ⇒ 原 T3 覆盖的「跨来源」面由 **T1**（不同 root）+ **T2**（同来源嵌套）**保住** ⇒ 总覆盖面**净增**。

| 缺口（SU 承诺覆盖） | 载体 | 对应变异 | 等级 |
|---|---|---|---|
| 不同 root 的同名模块 ⇒ 其子树内容丢失（原始缺口） | **T1** | ① 全量剪枝 ⇒ T1 红 | ✅ 变异反证 |
| **同来源**嵌套同名模块 ⇒ 其子树内容丢失 | **T2** | ② 仅同来源剪枝 ⇒ T2 红 | ✅（红绿**已实测**；**结构断言待补** ⇒ 若结构断言失败须**换载体**，⛔ 不得以「T1 足够」抹掉 T 轴） |
| `group:` 成员为 dotted ⇒ 漏判 | **T9** | ③ 判定点回退 ⇒ T9 红 | ✅ 变异反证 |
| 同一 root 下同名兄弟**不得**被登记为歧义（不得误伤） | **T3**（正控，与 T4 成对） | 若实现误登记 ⇒ T3 红 | ✅ 成对判别 |
| 歧义集扩大**本身**不报错 | **T6**（正控） | — | ◐ 行为取证 |
| `exclude` 不能豁免非法歧义引用 | **T7** | — | ✅（用例已存在，⛔ 不重复交办） |
| wildcard 展开名同样检查 | **T8** | — | ◐ 行为取证 |
| 模块名也是候选（K1） / module↔leaf 同名 | **T4 / T5** | — | ◐ 契约守卫（修复前后皆绿） |
| per-factory perspective（内层/外层可不同） | **T10** | — | ◐ 行为取证 |
| 遍历顺序无关 | **T11** | — | ◐ 行为取证 |
| 来源定义的退化读法 | **T15** | — | ◐ 行为取证 |
| 零回归 | **T13**（前后 pass 集合差集） | — | ⏳ **待跑**（零回归差集；⚠️ 截至本条尚未执行 ⇒ ⛔ 不得读作已取证） |

⚠️ **V22-21 判别力总账**：原始缺口由 **T1** 承载；**完整 T 轴**还需 **T2**（同来源嵌套剪枝）⇒ ⇒ **T2 不得删除或降级** ⇒ 若 T2 的结构断言失败 ⇒ 须补**替代载体**，⛔ 不得以「T1 足够」为由抹掉 T 轴。

#### 6.4 裁决五①/② 的归属同步

| 类别 | 修正 |
|---|---|
| ① **本条规范拒绝** | **删除 T3**（T3 不再是「不同来源同名被 `group:` 命中」的载体）⇒ 保留 T1 / T2 / T4 / T5 / T8 / T9 |
| ② **本条明确允许** | 补明：「**同一来源**的重名**即使被 `group:` 引用**，**也不登记为歧义**（⇒ 不触发硬错误）」+ 保留「⛔ **不保证**不会错连」的边界（F-14 残余）⇒ T3 归此类 |

#### 6.5 ⛔ 本条**不**做的事 + 交办

- ⛔ 不改 K1/T1 · 不改 harm · 不改其余 T 条目的夹具 · 不勾 V22-21 · 不转 Accepted。
- ⛔ **不**据「探针未见 `m2`」判定 T2 无效（该推理无效：`owner_of` 是「名字 → 单一来源」map，第二个同名 `m` 本就不产生新键 ⇒ 无 `m2` **不能**推出第二层不存在；且实测「变体② 下 T1 绿 / T2 红」**恰是**三层夹具应具备的差分）。
- **交办 builder**：① T2 补**实际对象链结构断言**（对 `s1` / `s2` 两侧分别确认「外层 `m` 是 SimModule → 其内部另有**同名** `m` → 最内部存在 `dup`」且为**不同对象」）⇒ 通过则**保留** T2；② T3 补 `r.ok == true` 断言；③ delta 的「**只在一侧出现**的实例名却被要求登记为跨来源歧义」场景**必须修正**（单一来源按 K1 不可能歧义 ⇒ 须补另一来源或改为两侧均有该名）；④ 重跑三类变异并绑定 case 名留档；⑤ 补齐其余 T 条目 + T13 差集 + witness 四选一。
- **交办 planner**：同步 proposal 的 AC-2 / AC-3 / AC-5 与本表的载体归属。

- **2026-12-13 · V22-21 回填（候选集 SU 的实现面落地 ⇒ 勾选本 ADR **最后一条**未勾判据；⛔ 判据文本不改 · ⛔ 不转 Accepted）**：
  - **触发与前置**：change `cpptlm-tlm-unit-b7-ambiguity-implementation`（2026-12-11 SU 的唯一实现面载体）已归档（2026-12-13）⇒ 实现（`collect()` 同名**不剪枝** = K1+T1 · Step 6 `group:` 命中判定按**实例名部分** = dotted 成员）+ main-spec delta 四条语义**同批落地**（实现 commit `9ffebe61` · delta 合入 commit `83ee516a`）⇒ 2026-12-11 SU 的落序守卫（`:348`）与「实现与 delta 同批」均满足。
  - **勾选**：**V22-21**（`:237`）⇒ 本 ADR **24/24 全勾**（**Status 仍 Proposed**，见末条）。
    - ⚠️ **读法声明**：本勾选的**操作语义**以 2026-12-10 SU（`:323`/`:329`）+ 2026-12-11 SU（`:376-380`）+ 2026-12-12 SU 为准，⛔ **非**按 `:237` 的字面全称读法（`:329`：「字面全称 SHALL 仅作条目编号锚，操作语义以本『裁定』为准」）。
  - **证据（case 名级 · 判别力优先）**：
    ① **硬错误 + 专属消息 + 被命中名字**：`[b7-ambiguity]` **12 例**（T1/T2 同名模块子树 · T4 模块名候选 · T5 module↔leaf 同名 · T8 wildcard · T9 dotted · T11 顺序无关 · T3/T6/T15 正控 · T7 `exclude` 前判定 · T10 perspective）⇒ 断言**专属消息**「命中跨层同名实例」+ 被命中名字（⛔ 不仅断言 `ok == false` ⇒ 排除「任何硬错误都算通过」的假绿）。
    ② **决定性变异（2026-12-12 SU「6.2」期望表 · 逐条吻合）**：① 全量恢复同名 `continue` ⇒ **T1/T2/T9 红**（T3 绿）；② 仅对同来源保留 `continue` ⇒ **仅 T2 红**；③ 判定点回退为完整字符串比较 ⇒ **仅 T9 红** ⇒ 两处改动**各自独立承重**。
    ③ **零回归（T13 · 前后 pass 集合**逐项**差集）**：**前 255 例 / 后 259 例全绿**（同一工作树仅实现侧回退）⇒ **回归差集（before PASS \ after PASS）= 0** · **新增集 = 4 例**（T1/T2/T9/T11）· 5 份可运行 `group:` 配置的仿真输出**逐字节相同** ⇒ 「既有配置零新增报错」成立。⚠️ **配置面枚举口径（2026-12-13 P1 已闭合，本节原表述有误 ⇒ 以此为准）**：命令 `grep -l '"group:' configs/*.json examples/**/*.json` ⇒ **7 份**；**可独立运行 6 份**（A 跑 5 份 + 本轮补测 `configs/soc_cluster_a.json` `rc=0`；⚠️ 该文件**未入库**（`.gitignore:47` 的 `configs/soc_cluster_*.json`，由 `examples/demo_e2e_hierarchical_soc.py` 生成）⇒ 「干净 checkout 可复现」的判据集合是**已入库的 5 份**）；`configs/base.json` 为**模板片段**（`include` 的 `configs/common/modules.json` **存在**，但只定义 `l1_template`，而 base 的连接引用未定义的 `l1`）⇒ `rc=139`，且 **Oct-08 基线二进制同样 `rc=139`** ⇒ **pre-existing · 不属本 change 新增报错**（⛔ 原记「planner 记 7 份含 .py 生成器 / 缺 include 文件」两项均不成立：`.py` 命中为 **3 份生成器**且**不**计入 JSON 口径（`grep -rl '"group:' --include="*.py"` ⇒ 3）；include 目标文件**存在**）。零回归结论**以 T13 全套 pass 集合差集为准**，不依赖该枚举口径。
    ④ **witness 四选一（AC-9）= `no-op`**：去掉守卫后，跨壳形态（重复实例**只在嵌套壳内**）的连接被**静默丢弃**（装配成功、stderr 全空）⇒ 与 2026-12-11 SU「裁决三」（`:378`：「⛔ **不再**声称『移除 guard 会产生跨壳错连』…`ModuleGroup::resolve()` 返回**字符串**、不取实例指针…Step 6 …」）**一致** ⇒ 「跨壳错连」面**未关闭且未证实**（`:379`）⇒ 见下条。
  - **⚠️ 措辞落差对齐**：2026-12-13 的 delta 合并后，main spec `:181` **不再**含「（`group:` 连接 SHALL NOT 跨壳错连）」括注（该括注是 2026-12-10 SU 的**危害链复述**）。**本次接受该移除**，理由：① **就该括注所在的规范句**而言，可执行义务**未变**（仍为「`group:` resolve 命中歧义名 ⇒ 装配 SHALL 硬错误」；dotted / wildcard / 同名不剪枝属同批 delta 的**正向增强**）；② 若把该复述括注保留为独立全称 SHALL，反而与同批落地的 `:196`「该形态的**跨壳错连未被关闭** ⇒ 归 `ADR-X.22` F-14」**字面冲突** ⇒ 移除它消除的是**潜在矛盾**，而非撤销义务；③ F-14 残余指针已**正向替换**为 `ADR-X.22` F-14 + 具名载体 `cpptlm-module-group-instance-registry-fix`（`grep "ADR-X.23.*F-14"` ⇒ **0 命中**）⇒ 残余风险**未被删除**，仍有具名载体。
  - **⛔ 保留的限定（R7 部分闭合 · `:379`）**：本条**只**关闭「**歧义引用**」面；「**跨壳错连**」面**未关闭且未证实** ⇒ **⛔ 不得表述为「R7 完全闭合」**；F-14 家族（组表按名覆盖 / 跨装配残留 / 失败清理误摘）⇒ 归具名载体 `cpptlm-module-group-instance-registry-fix`（**已登记 · user 已批准 · 待立项实施**）。
  - **⏳ 后续复测义务**：具名载体落地（改 `ModuleGroup` 的解析 / 实例表机制）⇒ **witness 四选一必须重跑**（本条的 `no-op` 结论建立在「resolve 返回字符串 + 按名查当前 factory 局部表」之上）⇒ 若结论变为「错误绑定」⇒ **main spec `:181` 与 `:196` 须一并复核**，本条限定措辞亦须同步。
  - **⚠️ 门槛口径漂移（交 user / planner 裁决；architect 不单方面择一）**：`:309`（「json-assembly 归档 ∧ C2 归档 ∧ V22 全勾」）· `:359`（「剩余门槛 = … ⑤ waiver + ⑥ 具名载体**立项**」）· `.rddf/improvement-approved.md`（「剩余门槛 = V22-21 闭合 + 具名载体**实现** + 本 waiver 之外的用户裁决」）三处对「具名载体**立项** vs **实现**」的口径不一致 ⇒ 本条**不**代为择一 ⇒ 交 user / planner 裁定（**其余判据的闭合状态不受该漂移影响**）。
  - **⛔ 本条不做**：不改 D1~D8 正文 · **不改 V22 判据文本**（`:237` 仅**勾选** + 追加回填标注；本条记录对齐说明）· 不改 requirement 标题 · 不加全局唯一性 SHALL · **不转 Accepted**（**AC-2 waiver 已由 user 于 2026-12-11 授权 planner 代签并落 `.rddf/improvement-approved.md`「AC-2 waiver 记录」· ③ 的 AC-1 已闭合**；但该记录**明文**「⛔ 不构成 `ADR-X.22` 转 `Accepted` 的授权」⇒ 剩余门槛 = **具名载体的实现 / 残余闭合** + **本 waiver 之外的用户对转 Accepted 的显式裁决**；且 ③ 的 **AC-2**（基线快照入交接包 · ◐）/ **AC-5**（本 spec Purpose 归零 · ❌）/ **AC-7**（表述更正块 · ◐）/ **AC-9**（交接包补写 · ❌）仍未闭合）· 不改 `ADR-X.23`。
  - **2026-12-14 · G-3 回填：`:347` 的「F-14 载体具名」义务**已履行**（architect · ⛔ 按 append-only 纪律**不改旧行**，本条为 supersede 记录）**：
    - **义务状态**：`:347`（2026-07 SU 的 SF-2）写「建议具名载体 `cpptlm-module-group-instance-registry-fix`（承接：组表覆盖风险 + 剪枝缺口 + R7 残余）⇒ **当前无活载体 ⇒ 须 planner 立项登记**」⇒ **该义务已履行**：planner 已立项登记（`.rddf/improvement-suggestions.md` 登记行）· 实施由**两个已归档 change** 承接（**D3** = `cpptlm-module-group-unregister-delete-removal` · **D1/D2/D4/D5** = `cpptlm-module-group-instance-registry-fix`）· 决策真源 = **`ADR-X.24`**（Proposed · oracle 3 轮 · 0 BLOCKER）· 验收报告 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md`（13/13 AC pass · 判别用例 9 例 / 66 assertions · 4 处决定性变异必红）。
    - **F-14 三面的闭合情况（⛔ 不改判据文本、不改 `:35` 缺陷表）**：本载体已闭合 F-14 的**组表覆盖 / 跨装配残留 / 失败清理误摘**三面（`ADR-X.24` D1/D2/D4/D5 + `openspec/specs/module-group-wildcard/spec.md` 的 clarifying delta 已合入 main spec）⇒ `:350` 残余登记中「**组表覆盖风险**（F-14 全量修复另立载体）」的**载体指针已可消解**；但 `:350`/`:379` 的**限定文字本身保留**：**R7 仍为「部分闭合」** ·「『跨壳错连』面**未关闭且未证实**」· witness 四选一复测结论 = **`no-op`**（与本 ADR 2026-12-13 SU 一致 ⇒ 未触发「复核 main spec `:181`/`:196`」分支）⇒ ⛔ **不得**写「R7 完全闭合」。
    - **`:346` 的相邻义务**：该条（「候选集收窄 delta」义务）**已由 A**（`cpptlm-tlm-unit-b7-ambiguity-implementation`）消解 ⇒ 「当前无活载体 ⇒ 静默失效」的表述**已不适用**（⛔ 旧行不改）。
    - **⚠️ 仍未闭合（须 user 裁决 / 后续 change）**：① `ADR-X.22` 的**门槛口径漂移**（`:309` / `:359` ⑤⑥）与 `ADR-X.22` **转 Accepted** ⇒ **须 user 显式裁决**（architect 不单方面择一）② `ADR-X.24` 的 `V24-3` ① 失败点步骤 + 后两种复合壳形态未取证 ③ `ADR-X.24` 的三项 critic backlog（**S1** 可达 / **S4** latent / **S8** 仅诊断面）已由 architect 裁决为**维持 backlog**（不升为 D2/D4 修订）⇒ 详见 `ADR-X.24` §Status Update 2026-12-14「G-5 收口」条。
  - **📌 `:12` 元数据滞后（按 append-only 纪律不改旧行）**：`:12` 的「V22-10 / V22-21 / V22-2 **未勾**」清单已分别由 2026-12-11（V22-2 / V22-10）与 2026-12-13（V22-21）回填**supersede** ⇒ 本 ADR 现 **24/24 全勾**；`:359` 的「V22-10 / V22-21 / V22-2 未勾」同由本条 supersede。**另两处同类滞后同由本条 supersede（均不改旧行）**：`:214`（Verification 前言）的「⚠️ 其中 **V22-2 的取证仍未闭合**」（由 2026-12-11 的 V22-2 回填 supersede · **非本次引入**）· `:5` `## Status` 行的「待立项」（json-assembly 已于 2026-12-10 归档；⛔ `Status` 仍 **Proposed**）。
  - **📌 b7 验收的 AC-7 partial 已由本次更正闭合**：两份已入库证据报告的「`[v22-10]` 3 例」计数与过滤口径已按本条更正为 **2 例**（见 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md` 文首更正块）⇒ b7 验收的 `AC-7` partial **闭合**；⚠️ 机读判决 `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-b7-ambiguity-implementation.json` 的 `partial_acs: ["AC-7"]` 仍记旧态 ⇒ **该缓存属 verifier 写集** ⇒ ⛔ architect 不代改 ⇒ **交办 verifier 更新**（判定结论不变：10 pass / 1 partial→0 / 0 fail）。
  - **关联**：已入库验收报告 `.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-implementation-verify.md`（11 AC：10 pass / 1 partial / 0 fail）· 交接包 `.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-implementation-handoff.md` · 实现 commit `9ffebe61` · delta 合入 commit `83ee516a` · 审稿记录 `.rddf/reviews/ADR-X.22.md` §十二（oracle → critic）· ⚠️ 归档目录 `openspec/changes/archive/2026-12-13-cpptlm-tlm-unit-b7-ambiguity-implementation/` 按 `.gitignore:64` **不入库** ⇒ 引用**仅限本地**；主证据锚定上述 commit 与已入库报告。

- **2026-12-14 · G-4 收口：`Proposed` → `Accepted`（user 裁决「G4: Accept」· architect 落盘）**：
  - **生效依据（逐条可复算）**：① **`V22-1`~`V22-23` + `V22-19b`（共 24 条）**判据 **24/24 已勾选**（2026-12-11 / 2026-12-13 回填，见本段前述各条；⚠️ 本 ADR **无** `V22-24`）② `:347` 的 **F-14 具名载体义务已履行**（载体 `cpptlm-module-group-instance-registry-fix` + D3 已归档，见 2026-12-14「G-3 回填」条）③ 收口载体 `cpptlm-tlm-unit-assembly-v22-closeout` **已归档**且 delta 已合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md` ④ 其**验收报告已补齐**（`.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-verify.md`，2026-12-14 回溯补建 · 7/7 AC 取证）。
  - **已知残留（接受，⛔ 不得写成「已全部验证」）**：
    - **R7 仍为部分闭合** —— 「跨壳错连」面**未关闭且未证实**；witness 四选一复测结论 = **`no-op`**（与本 ADR 2026-12-13 SU 一致）。本 SU **不**改写 `:350` / `:379` 的限定文字（append-only）。
    - **门槛口径漂移**（`:309` 的「json-assembly 归档 ∧ C2 归档 ∧ V22 全勾」vs `:359` 的「剩余门槛 = ⑤ waiver + ⑥ 具名载体立项」）⇒ **以本 SU 为准**：两者均已被「user 裁决 Accept」覆盖，登记为**历史口径**（⛔ 不改旧行）。
    - `V22-2` / `V22-10` / `V22-21` 的取证等级与计数口径见 2026-12-11 / 2026-12-13 两条 SU（本 SU 不重复）。
  - **⚠️ 与旧结论的关系（必读，防误读为自相矛盾）**：`:359` 的「本 ADR **仍为 Proposed**」以及 `:362` / `:497` / `:502` / `:515` 各 SU 里的「本条不转 Accepted」均为**当时点 / 当时条**的限定语，已被**本 SU（user 2026-12-14 裁决 Accept）supersede**。⛔ **判据闭合度与残留限定未变**：`V22-1`~`V22-24` 仍以 2026-12-13 的 24/24 勾选为准；`:350` / `:379` 的「**R7 仍部分闭合 / 跨壳错连面未关闭且未证实**」**继续有效** ⇒ 读者不得据 `Accepted` 反推「V22 全部验证通过 / R7 已闭合」。
  - **已知缺口（已接受 · 未验证 · ⛔ 不得据此反推「已全部验证」）**：
    - **三条判据缺口（2026-12-13 SU 已登记，本次接受不消除）**：① `group:` 命中顺序（`exclude` 前）**无判别力载体**（现有 `[naming]` 用例均不带 `exclude`）② `V22-2` 专测夹具**顺序依赖**（单独跑 `[port-decl]` 红、套件内绿）③ `V22-23` 的「变异去 `set_host` 必红」**无专测**（审计记为手工验证）。
    - **候选集交付面（③）的变更级 AC**：`AC-2`（基线快照入交接包 · ◐）/ `AC-5`（本 spec Purpose 归零 · ❌）/ `AC-9`（交接包补写 · ❌）**仍未闭合**（`:515` 登记；`AC-7` 已由 `:522` 闭合）⇒ 属**变更交付面**残留，**不属本 ADR 的判据面**，指向后续载体处理。
  - **⛔ 本 SU 不做**：不改 D1~D8 正文 · 不改 V22 判据文本 · 不改 requirement 标题 · 不加全局唯一性 SHALL。

- **2026-12-15 · V22-20 路径集修正（5 → 4；对齐 `ADR-DGPU-08` §2.4 4 头契约 · `cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` AC-6 前置①）**：
  - **触发**：`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` AC-6 前置①；d7 要放开 `include/tlm/pcie/pcie_endpoint_ip.hh`（`ADR-X.20` D7 / V-10 子项 B）；V22-20（`:236`）的「两组冻结头 … 真实路径」5 条含该文件，而契约真源 = `ADR-DGPU-08` §2.4（`:110-117` 的 4 头；⚠️ `:116` 把 `include/bundles/pcie_bundles_tlm.hh` 笔误写成 `include/tlm/gpu/...`，同文件 `:35` / `:289` 为正确路径，同 `ADR-X.24:100` 已登记）+ `openspec/specs/cep-core-contracts/spec.md:165` 的「4 个 frozen headers」；本 ADR `F-18`（`:39`）已记录两套清单曾不同。
  - **裁定（supersede `:236` 路径集 + 「两组」字面读法）**：V22-20 的「真实路径」及「两组冻结头零 diff」的**有效真实路径** SHALL 读作以下 **4 条**：`include/abi/cpptlm_emulator.h`、`include/tlm/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm/gpu/pcie_display_device.hh`。`include/tlm/pcie/pcie_endpoint_ip.hh` 契约上**不属 `ADR-DGPU-08` §2.4 的 4 头冻结集**（IC5 manifest 原作的 `include/tlm/gpu/pcie_endpoint_ip.hh` 自始磁盘不存在 ⇒ 该条非真实冻结载体）；但它当前仍被 `test/test_cep_module_factory_seam.cc:136` 的 frozen 向量与 `test/test_tlm_unit_kernel.cc:816` 的 A-13 `must_not_change` 机器锁着（`ADR-X.20` F-13 `:41` / D7 `:126`/`:130` 已登记其现状）—— 该两处守卫的移除由 d7 AC-2 / AC-3 承接。本条仅裁定 V22-20 的冻结路径集，⛔ 不读作「IC5 判据面整体 = 4 头」（`ADR-CEP-07:112` 决策 6 另列的 `include/tlm/cache_tlm.hh` 不属本条范围）。
  - **precedence**：本条与 `:39`（F-18）/`:236`/`:248` 中凡「IC5 组含 `pcie_endpoint_ip.hh`」或「两组 5 路径」的字面表述冲突时，**以本条为准**；旧行按 append-only 保留仅作历史记录（两组清单确曾不同），不重写。V22-20 的 `[x]` 不因本条推翻、亦不因本条重新取证（既有 IC5 假绿登记仍有效）。
  - **不变**：V22-20 的 `simulate_instantiate` 签名不变要求不变；IC5 假绿警告不变；D1~D8 / V22 条目正文 / Status / 其他 SU 不改。`D5`（`:110`）/ 选项 E（`:156`）的「属 IC5 冻结头」**理由**随本条失效（结论仍由「9+ 类覆写会绕过」独立成立）；`ADR-DGPU-15:23` 与 `src/tlm/pcie/pcie_endpoint_ip.cc:187/:620`、`docs/implementation/module-param-baseline.md:119`、`obj-cep-platform.md` `:26016`/`:26610` 的同款复述登记为跨文档指针待同步（⛔ 不改其正文）；d7 AC-8 的注释同步清单须补入 `pcie_endpoint_ip.cc` 两处。
  - **未闭合 / 交办（⛔ 本 SU 不宣称已闭合）**：
    1. main spec `openspec/specs/tlm-unit-assembly-surface/spec.md:169` 的 `tlm-unit-frozen-surface` 正文 5 路径 SHALL 须由 planner/builder 以 delta `## MODIFIED` 同批改 4 条（`:171` 签名句与 `:172` 假绿禁令不动）⇒ **仅本 SU 不足以闭合 `V22-20 ↔ main spec` 一致性**。**并须 planner 同步**：纠正 `.rddf/improvements/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip.md:29/:93/:117` 的「无需/无 spec delta」断言（与 `:169` 直接冲突），并把该 `tlm-unit-frozen-surface` MODIFIED delta 列为 d7 的**第三前置**（delta 落盘前 ⛔ 不得改 `pcie_endpoint_ip.hh`）；`cep-core-contracts` 锚点 `:163` 一并校正为 `:165`；
    2. `ADR-X.24` 的冻结面判定（`:99-100`）/ `V24-7`（`:151`）的 5 路径已由**同日** `ADR-X.24` 追加 SU 落盘（本 diff）同口径 supersede（保留 `V24-7` 已勾状态与零 diff 实测为历史事实；5 路径超集零 diff ⇒ 收窄 4 路径子集仍成立）；
    3. `json-assembly` improvement AC-12「真实 5 路径」→「4 路径」（planner）；
    4. 其他「5 路径」文本载体：`.rddf/roadmap/objectives/obj-cep-platform.md` Entry #579 ⑤「5 路径零 diff」历史散文按本条 precedence 读（append-only 不改）· 归档件 `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-json-assembly/proposal.md:81` 为历史记录不改 · `ADR-DGPU-15:23` / `module-param-baseline.md:119` / `pcie_endpoint_ip.cc` 见上条指针待同步。
  - **关联**：`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` AC-6①；`ADR-DGPU-08` §2.4（`:110-117`）/`:35`/`:289`；`ADR-X.20` D7 / V-10；`ADR-X.22` F-18（`:39`）/ V22-20（`:236`）；`cep-core-contracts:165`；`ADR-X.24` 2026-12-15 SU。

- **2026-12-16 · PPR-18 实现闭环回填（supersede 2026-12-11 SU 的「PPR-18 当前未满足」条）**：提交 `684feea6` 已按 `ADR-X.22` 2026-12-09 SU 的裁定改实现 —— `src/core/module_factory.cc` 两方向子图（固定 Request → Response）各取至多一个 witness，两桶都检查后统一失败；`test/test_tlm_unit_directional_cycle.cc` 增/改 `DC-B9`（两不相交环分别报出）+ `DC-B9b/c/d`（同桶只报一个 witness / 仅单方向有环）并经决定性变异 M1/M3 验证。⇒ `openspec/specs/tlm-unit-packet-plane/spec.md` 的 PPR-18 场景现已满足；`ADR-X.21` 的「PPR-18 阻塞 Accepted」解除。`ADR-X.21` 的 Status 仍为 Proposed，转 Accepted 待 user 显式 Accept 裁决（见其 2026-12-16 SU）。本条不改变本 ADR 的 D1~D8、V22 判据与既有残留登记。

  > **2026-12-16 续**：user 已显式 Accept，`ADR-X.21` Status 已转 Accepted（见其同日收尾 SU）；前段「仍为 Proposed / 待 Accept」为上一时点记录，以本续条为准。

- **2026-12-18 · P5 叶子壳化试点（`cpptlm-tlm-unit-p5-leaf-shell-pilot`）· exposed 面收紧（append-only）**：
  - **触发**：change `cpptlm-tlm-unit-p5-leaf-shell-pilot`（设计真源 `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` v0.2.1）落地 `TlmUnitPacketShell` 业务映射 + 「Bundle 不越壳」装配守卫。
  - **SU 条款**：
    1. `TlmUnit` 条目的 `outputs`/`inputs` 解析面**收紧为仅 `TlmUnitPacketPort*`** —— 解析为 ChStream 端口**或 `nullptr`（未引用声明也拒）**⇒ 装配硬错误；两落点：声明期（本层 Step 4.5 后、Step 5/6 前，**角色无关解析** = 同时尝试 `getInternalOutputPort` / `getInternalInputPort`）+ 连接期 Step 7c 兜底（按 `exposed_owner_is_tlm`，端口非 `TlmUnitPacketPort*` ⇒ 硬错误，非 `isBound` 文案）。非 `TlmUnit` 容器的 exposed ChStream 语义不变（零误伤）。
    2. 壳侧业务映射试点口径：`L := TxnBlock.len`（`1 ≤ L ≤ 8`）、`size == len`（独立协议 size 字段归后续设计 O-3）；`Packet::cmd` 白名单 `{CMD_READ, CMD_WRITE}` 且响应还原（3 参 `encode_external_response`）；`type_id` **只查已注册、不校验载荷布局**（O-7c 登记不改）。
    3. 试点壳能力边界 = 「Cache 族 · 单入向 · 单出口」生产壳（⛔ 非通用壳）；映射 helper 在壳侧，`include/core/tlm_unit_codec.hh` 零 diff；4 冻结头 / 23 ABI 零改动。
  - **不改**：D1~D8 正文 / V22 判据文本 / Status。
  - **关联**：`openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/` · `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` · 实现 `src/core/tlm_unit_packet_shell.cc` / `src/core/module_factory.cc` · 用例 `test/test_tlm_unit_leaf_shell_pilot.cc`。

- **2026-12-20 · `ADR-X.25` 实施同步（D3/D7/V22-19 口径扩展；append-only · 不改决策文本）**：
  - **触发**：`ADR-X.25` 6 change 实施落地（`general-resolver` / `root-cycle-detection` / `txn-runtime` / `blueprint-base`）。
  - **SU 条款**：① D3「`parent.child.label` 不可表达 / L2 单层」在 TlmUnit Packet 平面修订为任意深度解析（v1 无 `/` 根锚点；父自身端口↔子端口静态 `PortPair` 桥接仍不做，走递归别名或父独立内部端口 `PortPair` + C++ 转发逻辑边登记）；② D7 跨层环范围外修订为**根级全树环检测**（端口粒度节点 + `AssemblyContext` 按 `(owner, generation)` 汇总 + 逻辑转发边入图）；`V22-19`/`V22-19b` 相关口径按 `ADR-X.25` 更新；③ 蓝图契约在主 spec 侧由 `tlm-unit-assembly-surface` delta 增补 `tlm-unit-blueprint-base` requirement（单次装配/冲突/多 bank/非法输入硬错误）；④ 非 TlmUnit 旧路径零回归。
  - **不改**：本 ADR D1~D8 其余条款、V22 判据文本、Status（Accepted）。
  - **关联**：`ADR-X.25` · main spec delta `openspec/changes/cpptlm-tlm-unit-blueprint-base/specs/`。

- **2026-12-24 · 载体文档路径迁移登记（append-only · 不改正文）**：
  - **触发**：change `cpptlm-tlm-unit-retire-poc` 退役 PoC 代码面与 spec 后，**载体文档** `docs/architecture/17-tlm-unit-poc-verification.md` 已从真源 1 移出，归档至 `docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md`。
  - **本文正文中的旧路径 = 允许保留的历史引用**（`:249`「设计目标」段引用 doc17，⛔ 按 ADR 不可变纪律不改写正文）；**解析入口 = 归档全路径**（上式）。
  - **⛔ 不改变**：本 ADR D1~D8、判据文本、Status（Accepted）、既有回滚路径。
  - **关联**：`ADR-X.18` 同日 SU（该 ADR 是 doc17 的载体声明方）· 决策记录 `.rddf/reviews/17-tlm-unit-poc-verification-archive.md`。

- **2026-12-31 · 落点 scoped 调整（`cpptlm-tlm-unit-traffic-generator` · append-only · 不改决策正文）**：
  - **触发**：change `cpptlm-tlm-unit-traffic-generator`（决策真源 `ADR-X.29` / `ADR-X.30`）落地 MemMapped 流量发生器两壳 `MemMappedTrafficGeneratorShell` / `MemMappedTargetShell`。
  - **条款（D6 的 scoped 调整）**：D6「实施对象 = 新的生产 `TlmUnit` 派生类族（**进 `cpptlm_core`**）」对**本 change 的两壳**读作落叶子侧库 **`cpptlm_stream_bundle_leaf`**（不进 `cpptlm_core`，无静态库环）；壳 `.cc` 内静态自注册 + `ensure_mem_mapped_traffic_generator_shell_registered()` / `ensure_mem_mapped_target_shell_registered()` 幂等入口 + `ModuleFactory::registerModule<ShellT>`（⛔ 不进 `modules_cluster.hh`）；`--list-types` 经 `cpptlm_sim` 链接叶库（whole-archive 拉入）取证；两壳类型名进 `include/core/param_admission.hh`。D6 其余条款（命名不含 `poc` 子串等）不变。
  - **不改**：D1~D8 其余条款、V22 判据文本、Status（Accepted）；⛔ 无 `Superseded-By` 四字段横幅、⛔ 无 §6.1 登记行；依据 `ADR-X.27` D27-4 先例（纯 SU append）。
  - **关联**：`openspec/changes/cpptlm-tlm-unit-traffic-generator/design.md` §2（精确白名单）；`ADR-X.29` / `ADR-X.30`。

## 修订记录

- **2026-12-25 · Tier 1a · 事实勘误（路径）**：正文活引用 `include/tlm/` → `include/tlm_legacy/`（1 处 / 行 39）；base commit `d53690a9`；依据 Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`；**决策语义零变**（仅路径前缀替换，无决策增删改）。

- **2026-12-25 · Tier 2 · SU 决策口径回写（冻结路径集 5 → 4 · consolidation）**：`## Verification` V22-20 的「两组冻结头 / 5 条真实路径」回写为本 ADR 2026-12-15 SU 裁定的**有效 4 头** + `pcie_endpoint_ip.hh` 的机器锁现状说明。**等价性**：原正文语义 = 「两组冻结头零 diff · 真实路径 5 条（含 `pcie_endpoint_ip.hh`）」⇒ 当前有效语义 = 2026-12-15 SU 裁定「有效真实路径 SHALL 读作 `ADR-DGPU-08` §2.4 的 4 头；`pcie_endpoint_ip.hh` 契约上**不属** 4 头冻结集（IC5 manifest 原作的 `include/tlm/gpu/pcie_endpoint_ip.hh` 自始磁盘不存在 ⇒ 非真实冻结载体），但仍被 `test/test_cep_module_factory_seam.cc:136` 的 frozen 向量与 `test/test_tlm_unit_kernel.cc:816` 的 A-13 `must_not_change` 机器锁着（移除由 d7 AC-2 / AC-3 承接）」+ precedence「以本条为准」⇒ 回写后语义 = 与该 SU 一致；⛔ V22-20 `[x]` 不推翻、⛔ 不重新取证、⛔ `simulate_instantiate` 签名不变要求不变、⛔ IC5 假绿警告与两条 bogus 路径（豁免项）原样保留。依据 `ADR-GOV-01` D3(b) + D5 + 本 ADR 2026-12-15 SU（裁定 + precedence）；base commit `d53690a9`；oracle + critic 双审（报告 `.rddf/reviews/adr-x-stocktaking-tier2-round2-review.md`）；**决策语义零变**（既有 SU 原文零改动）。
