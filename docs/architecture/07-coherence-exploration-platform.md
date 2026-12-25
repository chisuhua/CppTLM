# 07 — Coherence Exploration Platform(CEP)一致性互联仿真平台

> **状态**: ✅ **v0.2 治理收口**(2026-11-11,per 台账 Entry #339)—— **总纲**(唯一入口)+ 9 篇 CEP 子文档(`cep/`);⛔ **本文不承载「逐实例 / 逐族」的实施状态**(那是台账 `§4.0-a` / `§6.2` / `§11` 的职责;§2 / §8.3 里残留的**交付物起草状态列**属文档自述,不是实施达成度);⛔ **本文不承载架构决策**(见 `docs/adr/ADR-CEP-*.md`)
> **作者**: CppTLM build agent(architect mode)
> **真源分级**: 本文件是 **真源 1**(通用基础架构,per AGENTS.md §DOC HYGIENE 真源原则)
> **关联真源 1**:
> - [`01-hybrid-architecture-v2.1.md`](01-hybrid-architecture-v2.1.md) v2.1.10 §1.1(6 层 L1-L6 仿真层模型 — **与本文 §2 CEP 6 层正交**)
> - [`06-inter-module-network.md`](06-inter-module-network.md) v0.4(模块互联网络 + Bundle 二分类 + Python 拓扑契约)
> - [`06-bis-coherence-as-network-extension.md`](06-bis-coherence-as-network-extension.md) v0.3(将被本系列 supersede,顶部加 Status Update 段)
> **关联真源 3**(10 份 ADR v0.6):
> - [`ADR-CEP-00`](../adr/ADR-CEP-00-platform-charter-and-governance.md)(跨仓治理 + KPI 排队)
> - [`ADR-CEP-00A`](../adr/ADR-CEP-00A-real-source-anchor-map.md)(真源章节映射)
> - [`ADR-CEP-01`](../adr/ADR-CEP-01-fabric-collective-plane.md)(旁路平面 + 完成域判别)
> - [`ADR-CEP-02`](../adr/ADR-CEP-02-coherence-barrier-semantics-clarification.md)(canonical 10 流清单)
> - [`ADR-CEP-03`](../adr/ADR-CEP-03-fabric-collective-plane-internals.md)(Collective 内部 + SHARP R1-R5)
> - [`ADR-CEP-04`](../adr/ADR-CEP-04-sharer-tracker-abstraction-redesign.md)(Sharer Tracker D-5 重构)
> - [`ADR-CEP-05`](../adr/ADR-CEP-05-stub-cache-core-interface.md)(Stub Cache RN 投影)
> - [`ADR-CEP-06`](../adr/ADR-CEP-06-experiment-protocol.md)(实验输出协议)
> - [`ADR-CEP-07`](../adr/ADR-CEP-07-simulation-and-integration-semantics.md)(仿真语义 + 集成 seam)
> - [`ADR-CEP-NUMBER-MAP`](../adr/ADR-CEP-NUMBER-MAP.md)(编号预分配)
> - [`ADR-CEP-17`](../adr/ADR-CEP-17-ruby-slicc-protocol-family.md)(Ruby-SLICC 协议族接入 + 协议私有状态边界)
> **关联路线图**: [`phase-10`](../../.rddf/roadmap/phases/phase-10.md)+ [`objective-cep-platform`](../../.rddf/roadmap/objectives/obj-cep-platform.md)
> **关联跨仓**: ArchForge `09-coherence-protocol.md` + `microarchitecture/coherence-{protocol,bridge,domain}.md`(接口草案,本文仅引用)

> ## 📐 文件性质声明(**机器可读 · 批 3 拆分后**)
>
> **本文件 = 总纲(唯一入口)**。按层拆分的子文档在 [`docs/architecture/cep/`](cep/)。
>
> | 节 | 性质 | 实体位置 |
> |---|---|---|
> | **§4** invariant 总表 | **正文(定义处)** | ⛔ **就在本文件** —— 4 个消费方钉住(`cep_docs_sync_check.sh` / `test/cep_adr_parser.hh` / `test_cep_canonical_invariants.cc` / `ADR-CEP-00A §3.9`) |
> | §1 / §2 | 正文(导航图 + 6 层职责) | 本文件 |
> | §3 / §5 / §6 / §7 | **指针(非定义处)** | `cep/` 8 篇按层子文档(逐节桩首行写实体路径)+ **`cep/parity-baseline.md`**(H7 对拍基准规格 —— **不在 `§N` 体系内**,独立**验证手段**面) |
> | §8 | 正文(演进路线 + 治理不变量) | 本文件 |
> | §9 / §10 | 正文(列表) | 本文件 |
> | §11 / §12 | 指针桩 | 台账 / `docs/guide/cep-usage.md` |
| Status Update 附录 | **归宿指针**(决策 → ADR / 蓝图 → 正文 / 状态 → 台账) | 本文件(10 则全量 SU 已按台账 Entry #339 收敛) |
>
> ⛔ **引用纪律**:指 `§N` 时**以本文件为准**(节号体系不迁移);⛔ 不得在子文档另立节号。

---

## 1. 文档定位与真源关系

### 1.1 CEP 是什么

**Coherence Exploration Platform(CEP)** 是一个**协议中立的一致性互联仿真平台**,目标是让"用 CHI / CXL / TileLink-C / NVLink / UALink 中哪一个"这类**跨协议取舍问题**从"靠人脑推演"变成"可跑实验出数据"。

**框架级定位**(✅ 2026-10-20 拍板):**"支持做互相协议探索的"归入框架级,类比 gem5 Ruby network 做一致性探索** — gem5 从未把一致性探索做成 gem5 之外的项目,它是 gem5 框架能力;CEP 同理是 **CppTLM 框架能力**(per §1.4)。

它回答三类问题(per 平台目标):

| 类别 | 典型问题 | 依赖的 CEP 能力 |
|------|---------|----------------|
| **协议层** | snoop vs 目录 / 集中 Home vs 分布式 Home / 共享集跟踪粒度对延迟与带宽的影响 | §3 canonical 10 流 + §5 协议适配 + §4 守门 invariant |
| **互联层** | mesh / ring / tree、VC 数量、credit 深度、路由策略对一致性事务吞吐的影响 | §2 6 层骨架 + §6 仿真语义 |
| **目录层** | full-map / sparse / bloom / 分层目录对存储开销与误判流量的影响 | §5 Sharer Tracker 6 实现(caps 策略可插拔)|

### 1.2 与既有真源 1 的关系(不重发明)

**关键区分** — 两套 6 层是**正交**的,不是替代关系:

| 文档 | 6 层是什么 | 视角 |
|------|----------|------|
| **01 §1.1 / 06 §2.1** | L1 `tlm_generic_payload`+PacketPool / L2 MasterPort·SlavePort·PortPair / L3 ChStream / L4 StreamAdapter / L5 Bundle / L6 具体协议字段 | **仿真层 payload 传输模型** — 一次事务在 TLM 里怎么流动 |
| **本文 §2** | Core·TrafficGen / Stub Cache / Coherence Interface / Protocol Engine / Directory & Ordering Plane / Fabric Collective Plane / Fabric & Transport Plane | **一致性互联语义模型** — 一次一致性事务在协议意义上怎么流动 |

**关系**:01/06 回答"**怎么传**",本文回答"**传什么语义**"。CEP 的 L3(ChStream)+ L4(StreamAdapter)直接复用 01 §1.1 的既有机制,**不新造传输层**。

### 1.3 与 06-bis 的关系(supersede)

`06-bis-coherence-as-network-extension.md` v0.3 §7.3-§7.7 定义的 P2.0-P5 范围(CoherenceProtocol / CoherenceBridge / SnoopFilter / MesiGpuProtocol / CHI 完整协议 / IOMMU)被 CEP 完整继承。

**处置**(per `ADR-CEP-00 §3`):
- 06-bis 顶部加 `## Status Update` 段声明 supersede by CEP(正文**不动**,per AGENTS.md "ADR 不可变 + Status Update" 先例)
- 06-bis §5.2 `SnoopProbe` / §5.3 `SnoopRespBundle` / §5.4 `CoherenceMsg` / §2.2 跨仓同步契约 = **CEP 沿用**(不重发明)
- **P5 IOMMU 范围 reduction**:CEP 5 协议族**不覆盖** IOMMU 完整协议,需独立 ADR 签发 scope reduction 决策(per `ADR-CEP-00 §3` supersede 表 P5 行)

### 1.4 归口与治理(✅ 2026-10-20 拍板)

**定性**(用户决策):**"支持做互相协议探索的"归入框架级,类比 gem5 Ruby network 做一致性探索**。

**gem5 Ruby 类比**(实证,per `docs/research/gem5-coherence-protocols-survey.md:16-23` + `gem5-ruby-protocol-bridge-survey.md:43-48`):

| 维度 | gem5 Ruby | CppTLM CEP |
|------|-----------|-------------|
| 宿主框架 | gem5 | CppTLM |
| 仓归属 | **gem5 仓内** `src/mem/ruby/` | **CppTLM 仓内** `docs/adr/` + `docs/architecture/` + `include/tlm_legacy/cep/` |
| 协议可插拔机制 | SLICC `.slicc` 文件 | ProtocolEngine 插件 + 能力映射表 |
| 协议实例数(declared / implemented) | 6+ 协议族(MESI_Two_Level / MESI_Three_Level / MOESI_CMP_directory / MOESI_hammer / MOESI_AMD_Base / GPU_VIPER)| **2 来源族 / 16 adapter 实例**(工业 6 族 8 实例 + Ruby 1 族 8 实例,per §5.1)——⚠️ **「16」= 下界 / 目标口径**(per `ADR-CEP-12` 理由句);**已实现 = 8 实例 / 8 adapter**(工业 7 + 学术 1 `tilelink_c`),**Ruby 族 8 实例落地 0** ⇒ ⛔ 「16」不得读作「已实现 16」|
| 目录 / 探测结构多样性 | 不同协议各自实现不同 `.sm` 组件(`-dir.sm` / `-probeFilter.sm` / token 机制),**非**同一 `.slicc` 内变体 | SharerTracker **6** 实现 + caps descriptor(§5.2)|
| 探索产出 | 协议 / 拓扑 / 目录对比实验 | 同左(per `ADR-CEP-06` 4 件套)|

> **关键含义**:gem5 从未把"协议一致性探索"做成 gem5 之外的项目 — **它是 gem5 框架能力**。CEP 同理:**是 CppTLM 框架能力**,不是 dGPU 业务扩展,不是独立项目。

**能力覆盖类比(2026-10-20 调研补充,per `ADR-CEP-17`)**:既然 CEP 被定性为"框架级一致性探索能力",它**应该**能覆盖 gem5 Ruby 能探索的协议空间。调研结论:

| 维度 | gem5 Ruby | CEP 现状(2026-10-20) |
|------|-----------|---------------------|
| 协议实例数 | 8 个独立 `.slicc` | §5.1.2 已纳入 8 个(Ruby-SLICC 族),6 直接支持 + 1 需扩展 + 1 排除 |
| 消息模型 | RubyRequest / RubyResponse / RubySnoopResponse | canonical 10 流 **100% 覆盖,零新增流** |
| 目录机制 | directory / token / probeFilter 三形态 | SharerTracker **6** 实现 + caps descriptor(token 归属见 §5.1.3)|
| 协议可插拔机制 | SLICC 代码生成 | ProtocolEngine 插件(能力映射表待 CEP-12)|
| 验证手段 | Ruby 随机测试 | `deadlock_violations` / `memory_violations` 闸(per `ADR-CEP-06`)|

> **调研源**:[`docs/research/cep-coherence-protocol-space-survey.md`](../research/cep-coherence-protocol-space-survey.md) **v0.3**(5 类 21 份源:ArchForge 09 + gem5 Ruby 3 篇 + *Gen 算法族 **PDF 原文 3 篇 + 178 页博士论文 PDF 原文** + wiki 12 条目;36 条引文已逐条回溯 PDF)

**归口**:

| 范围 | 归 |
|------|----|
| CEP 框架级能力(本文 §2~§7)| **CppTLM 真源 1**(本文件) |
| 10 份 CEP ADR(真源 3)| **CppTLM 仓**(`docs/adr/ADR-CEP-*.md`,per `ADR-CEP-00 §5.1` 签发仓 = CppTLM)|
| 全部 C++ 实现 | **CppTLM 仓**(per `ADR-CEP-00 §2 Decision 1` 代码归口)|
| 5 个具体协议的**语义建模设计文档** | **ArchForge 真源 2**(跨仓镜像,**可选**,不构成 ADR 签发依赖)|
| topology 探索研究报告 | **ArchForge**(可选)|

**AGENTS.md:423 边界条款不触发**:CEP 属"建模框架(CppTLM)"而非"SoC 架构组件/拓扑/演进类"(per `ADR-CEP-00 §2 Decision 4` 豁免论证)。

**跨仓准入门**:ArchForge 协议接口 PR 未合入前,CppTLM 对应 OpenSpec change 不得从 Proposed Draft 转 Proposed(per `ADR-CEP-00 §2 Decision 3` 单 DRI + 准入门)。**注意**:这是**实施顺序**约束,不是**归属**约束 — CEP ADR 与 07 号真源 1 都在 CppTLM 仓(per `ADR-CEP-00 §5.1`)。

---

## 2. 6 层 CEP 架构

### 2.1 分层图(per `ADR-CEP-01 §2 Decision 1`)

```
Core / Traffic Generator
        │
        ▼
   Stub Cache Core                    ← §3 RN 侧投影,协议无关
        │
        ▼
Coherence Interface Layer             ← §3 canonical 10 流,协议无关
        │
        ▼
Protocol Engine                       ← §5 协议引擎插件(CHI / MOESI-GPU / MESIF / TileLink / UALink;CXL 2.0 / CXL 3.0 对称 / NVLink **仅 adapter + state spec,无引擎**;⚠️「引擎」口径 = 协议族引擎(5) —— 与 engine 文件(6,含 Null 外壳)/ adapter(8) 是三个不同的词 ⇒ 口径见 docs/guide/cep-usage.md §12.2.1)
        │
        ▼
Directory & Ordering Plane    ∥(横向并列,非堆叠)
        │                            │
        ▼                            ▼
Fabric & Transport Plane  ←──  Fabric Collective / Sync Plane
                                      ↑
                                §2.3 旁路平面(仅此层与上一层的"目录"并列)
```

**关键结构特征**:
- **Directory & Ordering Plane** 与 **Fabric Collective Plane** 横向并列,**彼此零调用边**(per `ADR-CEP-01 §3.3` 抓取点 1,可机器检查)
- 两者都向下消费 **Fabric & Transport Plane** 的服务
- CHI / CXL 配置下 Collective Plane 绑 `NullCollectivePlane` 可关闭(per `ADR-CEP-03 §2 Decision 3`)

### 2.2 各层职责

| 层 | 职责 | 协议无关? | 关键约束 |
|----|------|----------|---------|
| **Core / Traffic Generator** | 合成流量 / workload trace replay / snoop storm | ✅ | 参数化:命中率、MSHR 容量、响应延迟(per `ADR-CEP-05 §5`) |
| **Stub Cache Core** | 缓存行状态(I/S/E/M)、MSHR、驱逐、写回、snoop 命中查询 | ✅ | 只认 cache line + 权限,**不认 CHI UC/SC/UD/SD** |
| **Coherence Interface** | 一致性事务语义抽象 | ✅ | **canonical 10 流**(§3),不新增端口 |
| **Protocol Engine** | 抽象事务 → 具体协议通道映射 + 协议状态机 + 排序规则 **+ 声明本协议的排序假设与消息→VC 绑定**(`ordering_assumption` / `vc_binding`,per `ADR-CEP-12` schema) | ❌ | 只做映射,**不维护目录 / 不维护缓存行状态**(per `ADR-CEP-04` / `ADR-CEP-07` 边界);**排序假设 + VC 绑定属协议侧输入**,非框架开关(per 调研 F25,一手依据 `.pcc` 的 `Network { Ordered fwd; ... }`)|
| **Directory & Ordering Plane** | 地址归属解析 / sharer 跟踪 / 排序点 / 响应聚合 | ✅ | Address Resolver + Sharer Tracker + Ordering Point 三子平面(per `ADR-CEP-04`) |
| **Fabric Collective / Sync Plane** | 集合通信原语(REDUCE / BROADCAST / MULTICAST / BARRIER)| ✅ | **旁路平面**;group-scoped 完成纪律(per `ADR-CEP-03`) |
| **Fabric & Transport Plane** | 拓扑 / credit / 路由 / 背压 / **VC 分配(首要用途 = 死锁自由性论证载体;QoS 为次要用途)** | ✅ | 不解析 MESI/MOESI/CHI 状态(per `ADR-CEP-01` ADR-G 原则);**执行**(而非单边承担)死锁自由性论证 —— 输入来自 Protocol Engine 的排序假设 + VC 绑定声明(per 调研 F18 / 博士论文 §9.3.1;一手:VC 分配主语是 "assign messages to virtual networks",属协议侧)|

### 2.3 完成域判别规则(单规则推导所有同类争议)

```
requester-scoped completion → Coherence flow
group-scoped completion     → Fabric Collective Plane
```

**判别基础**:平面相对通用性 — 字段 F 可进入平面 P 的共享接口,当且仅当所有映射进 P 的协议都能为 F 赋予语义(允许赋值为"不支持")。

**两条 litmus test**(barrier 归属,per `ADR-CEP-01 §3.1`):
1. barrier 的 key 是**地址**还是**参与者组**?地址 → Ordering;组 → Collective
2. 完成条件数的是**事务**还是**参与者**?数事务(drain)→ Ordering;数参与者(N 个到达)→ Collective

---

## 3. canonical 10 条 Coherence Interface 流

> ⚠️ **本节为指针,非定义处** —— 实体见 [`docs/architecture/cep/coherence-interface.md`](./cep/coherence-interface.md)。
> ⚠️ **本节的 3.1 实体在 `coherence-interface.md`;3.2 / 3.3 实体在 `stub-cache-core.md`。**

### 3.1 清单(per `ADR-CEP-02 §2`,首次定义)

### 3.2 Stub Cache Core 的 RN 侧投影(per `ADR-CEP-05 §2`)

### 3.3 缓存核心协议无关性

## 4. 67 编号位 / 66 条守门 invariant 总表(单一真源)

> **计数(三段式口径,per oracle 全面架构审查 N1 / N2 修订 + 2026-10-21 两批新 ADR)**:
> - **实际定义数**:**66** = 11 + 7 + 6 + 5 + 7 + 3 × 10(**15 组**,各组条数之和)
> - **编号位**:**67** = 66(实际定义) + 1(`INV-CEP-04-IC4` **永久跳空**,被提及但从未定义)
> - **已落 owner ADR**:**66** —— 全部 invariant 均在其 owner ADR 正文中定义
> - 变动轨迹:Stage 0 基线 36 编号位 → `CEN-Ib11` 37 → `ADR-CEP-08`/`09`/`12`/`13` 各 3 条 + `ADR-CEP-07-IC7` + `ADR-CEP-06-IC5` ⇒ 51 → **2026-10-21 `ADR-CEP-11`/`14`/`15`/`16`/`07A` 各 3 条 ⇒ 67**
>
> ⚠️ **计数口径纪律**:`INV-CEP-04-IC4` 是**唯一跳空**;它被多处**提及**(说明为何跳空)但**从未定义** —— 计数脚本**必须区分「提及」与「定义」**,否则会多算 1 条(per 2026-10-21 实测教训)
>
> ⚠️ 本表是 **Stage 0 基线**;后续 ADR 落地后需同步本表 + `objective-cep-platform DoD 7` + `improvement A2` + `phase-10` **四处**。

| 组 | 数量 | ID 范围 | 定义位置 |
|----|------|---------|---------|
| **Coherence Interface** | 11 | `CEN-Ib1` ~ `CEN-Ib11` | [§3.1](#31-清单per-adr-cep-02-2首次定义) |
| **Stub Cache Core** | 7 | `INV-SC1` ~ `INV-SC6` + `INV-CEP-05-IC1` | [§3.2](#32-stub-cache-core-的-rn-侧投影per-adr-cep-05-2) |
| **Sharer Tracker** | 6 | `INV-CEP-04-IC1/2/3/5/6`(IC4 跳空)+ `INV-CEP-04-IC7` | `ADR-CEP-04 §11` |
| **Experiment Protocol** | 5 | `INV-CEP-06-IC1` ~ `INV-CEP-06-IC5` | `ADR-CEP-06 §3` |
| **Simulation + Seam** | 7 | `INV-CEP-07-IC1` ~ `INV-CEP-07-IC7` | `ADR-CEP-07 §3` |
| **Numbering** | 3 | `INV-CEP-NUM-IC1` ~ `INV-CEP-NUM-IC3` | `ADR-CEP-NUMBER-MAP §3` |
| **Ordering Point** | 3 | `INV-CEP-08-IC1` ~ `IC3` | `ADR-CEP-08 §3` |
| **Multi-VC / Deadlock Freedom** | 3 | `INV-CEP-09-IC1` ~ `IC3` | `ADR-CEP-09 §3` |
| **Capability Map** | 3 | `INV-CEP-12-IC1` ~ `IC3` | `ADR-CEP-12 §3` |
| **Coherence Domain** | 3 | `INV-CEP-13-IC1` ~ `IC3` | `ADR-CEP-13 §3` |
| **Protocol Version Locking** | 3 | `INV-CEP-11-IC1` ~ `IC3` | `ADR-CEP-11 §4` |
| **Stub Contract Tests** | 3 | `INV-CEP-14-IC1` ~ `IC3` | `ADR-CEP-14 §3` |
| **CacheTLM Alignment** | 3 | `INV-CEP-15-IC1` ~ `IC3` | `ADR-CEP-15 §3` |
| **06 Evolution Mapping** | 3 | `INV-CEP-16-IC1` ~ `IC3` | `ADR-CEP-16 §3` |
| **06-bis Artifact Disposition** | 3 | `INV-CEP-07A-IC1` ~ `IC3` | `ADR-CEP-07A §3` |
| **合计** | **67 编号位 / 66 实际** | | ⚠️ IC4 唯一跳空;后续 ADR 落地后需四处同步 |

**Sharer Tracker 6 条**(per `ADR-CEP-04 §11`):
- IC1:caps struct 字段值必须 ∈ enum 字面值(机器可检查)
- IC2:Sharer Tracker 内部 lookup / snoop_begin / snoop_fold 幂等
- IC3:5 个条目生命周期事件名 + 时序契约在 **6** 种实现一致
- IC5:`fabric_ingress_classify` 中 "table 命中 + epoch invalid" 窗口 = 正常服务放行(per R4)
- IC6:**6** 种实现 hazard 行为契约 `Hazard_NONE` / `Hazard_STALL` / `Hazard_CHAIN` 字面值收敛
- (IC4 未定义 — 编号跳空,per oracle v0.5 复审实证:ADR-CEP-04 仅定义 IC1/2/3/5/6)

**Experiment Protocol 5 条**(per `ADR-CEP-06 §3`):
- IC1:每次实验产出 4 件套,缺一件 = fail
- IC2:`metrics.json` 含 13 个必纳字段
- IC3:`deadlock_violations == 0 && memory_violations == 0`,否则 = 一致性违例,fail
- IC4:不可观测 metric 标 `not-collected` + reason,禁止省略/0/-1
- IC5:`memory_violations` 的判定必须覆盖 **SWMR + data-value 双不变量**,且报告须能区分违例类型

**Simulation + Seam 7 条**(per `ADR-CEP-07 §3`):
- IC1:`simulation_mode` 顶层唯一维度,协议插件无 `network.mode`
- IC2:`NullProtocolEngine` 是 ProtocolEngine 默认实现,10 流覆盖矩阵
- IC3:`NullCollectivePlane` 是 Collective Plane 默认实现
- IC4:CEP 模块注册走真实机制(`ModuleFactory::registerObject<T>` + `REGISTER_MODULE(T)`),**不发明宏形式**
- IC5:CEP 不破 23 ABI / frozen headers / `[[deprecated]]` 状态
- IC6:functional 模式 `avg_latency_cycles == 0` 必须成立
- IC7:ProtocolEngine 插件接口必须为组合维度预留接缝(声明 `ordering_assumption` + `vc_binding`,不实现组合逻辑)

**Numbering 3 条**(per `ADR-CEP-NUMBER-MAP §3`):
- IC1:`CEP-NN` 编号预分配表是编号单一真源
- IC2:不变量 id 与 ADR 编号命名空间分离,跨 ADR 引用必须加 `INV-` 前缀
- IC3:A14 编号口径冻结为 `06 §15.4`(P2.0-P5,无 P6)

---

## 5. Bundle 与协议适配

> ⚠️ **本节为指针,非定义处** —— 实体见 [`docs/architecture/cep/protocol-engine.md`](./cep/protocol-engine.md)。
> ⚠️ **按层分流**:5.1 → `protocol-engine.md` · 5.2 → `directory-ordering.md` · 5.3 → `collective-plane.md` · 5.4 → `coherence-interface.md`。

### 5.1 协议族 → 协议实例 → adapter 映射

#### 5.1.1 工业硬件协议族(6 族 / 8 实例)

#### 5.1.2 Ruby-SLICC 协议族(1 族 / 8 实例,per `ADR-CEP-17 §2 Decision 2`)

#### 5.1.3 协议私有状态边界(per `ADR-CEP-17 §2 Decision 4`)

#### 5.1.4 协议语义实例(按一致性模型索引)(5 语义,per `ADR-CEP-17 §2 Decision 7`)

#### 5.1.5 「转移表真源」判定式(T1–T4)与来源效力

### 5.2 目录策略可插拔(Sharer Tracker 6 实现,per `ADR-CEP-04 §2`)

### 5.3 集合通信旁路平面(per `ADR-CEP-03`)

### 5.4 Bundle 约束

## 6. 仿真语义与集成 seam

> ⚠️ **本节为指针,非定义处** —— 实体见 [`docs/architecture/cep/simulation-and-experiment.md`](./cep/simulation-and-experiment.md)。
> ⚠️ **按层分流**:6.1 / 6.2 / 6.4 → `simulation-and-experiment.md` · **6.3 / 6.3.1(传输层装配 seam)→ `fabric-transport.md`**。

### 6.1 simulation_mode 单一维度(per `ADR-CEP-07 §2 Decision 1`)

### 6.2 两种模式的推进差异

### 6.3 ModuleFactory 集成 seam(per `ADR-CEP-07 §2 Decision 3`)

#### 6.3.1 「经网络」的定义与拓扑分档(J-9)

### 6.4 Null 实现(解耦测试兜底)

## 7. 实验输出协议

> ⚠️ **本节为指针,非定义处** —— 实体见 [`docs/architecture/cep/simulation-and-experiment.md`](./cep/simulation-and-experiment.md)。
> ⚠️ **本节全部实体**在 `simulation-and-experiment.md`。

### 7.1 4 件套(per `ADR-CEP-06 §2`)

### 7.2 13 个必纳 metric

### 7.2.1 实验验证深度契约(per `ADR-CEP-06 §3`)

#### 7.2.2 「全绿」的两级判定(run-validity / hypothesis-verdict)

### 7.3 sweep / A-B 工具

## 8. 演进路线与阶段边界

### 8.1 Stage 划分(per `ADR-CEP-00 §2 Decision 3` KPI 排队)

| Stage | 内容 | change 数 |
|-------|------|-----------|
| **Stage 0** | Umbrella 启动(契约测试 + experimental + tools + 顶层真源 + lint)| 1 |
| **Stage 1** | Stub Cache + Sharer Tracker + Collective Plane + **CohIf 载体** + 5 协议实例(RN-F subset / `moesi_gpu` / `mesif` / CXL 非对称 / TileLink-C) | **10** |
| **Stage 2** | CXL 对称 DCOH + NVLink SHARP | 2 |
| **Stage 3** | UALink In-Network Compute | 1 |
| **合计** | | **14** |

**KPI 约束**:任一时刻 Proposed 并发 ≤ 1(CEP 内部);全仓 ≤ 3(AGENTS.md 硬上限)。**单一时钟真源**:`ADR-CEP-00 §2 Decision 3`。

> **本表只承载「Stage 划分 + change 数」**(2026-10-23 精简,per 台账 Entry #27):
> - **时间跨度(排期)不在本表** —— 排期真源 = `.rddf/roadmap/objectives/obj-cep-platform.md` **§4.0 排队总表**。单源纪律:具体季度值只在该处出现;本文件此前复制的 5 处季度值**已移除**。
> - **估时不在本表** —— 各 Stage 估时见同一文件 **§4.1 ~ §4.4**(Stage 0 的 **46 人日**是逐行重算值;`ADR-CEP-00 §2 Decision 3` 记的 30 人日为**初始估**)。
> - 原表用的是**变更前**的 change 数与季度数(与 `ADR-CEP-00 §2 Decision 3` 冲突)—— **已按权威口径更正**,对照见台账 Entry #27。

**创建 umbrella 前须先 archive ≥1 个既有 active change**(per AGENTS.md line 422 新提案门槛)。**✅ 前置已满足(2026-10-20)**:3 个既有 active 全部 **⏸ 暂存归档**(`--skip-specs`,0% 未实施),当前 baseline **0/3** → `cpptlm-cep-umbrella` **可立即创建**(per AGENTS.md「⏸ 两种归档语义必须区分」)。

**Stage DoD 两条回指**(per `ADR-CEP-17 §2 Decision 9` + `ADR-CEP-06 §3`):
1. **组合能力不进 Stage 1-3 DoD** —— "分层 + 异构"组合**可做但走人工声明 + 实验证伪**,**不承诺自动化**;不得写入任何 Stage 的 DoD
2. **验证深度按 `verification_mode` 声明** —— 每次实验须声明 `exhaustive` / `bounded_random` / `sampled` 与 `verification_scope`;**不含**穷尽验证保证(per §7.2.1)

### 8.2 06-bis P2.0-P5 → CEP 承接映射

| 06-bis 阶段(per `ADR-CEP-00A §3.2` 实证) | CEP 承接 |
|---------------------------------------------|---------|
| **§7.3 P2.0** CoherenceProtocol C++ 实现 | `ADR-CEP-04 §6` + `ADR-CEP-03 §3.2` R3 |
| **§7.3 P2.1** CoherenceBridge C++ 实施 | `ADR-CEP-01 §2 Decision 1` programmatic bridge 路径 |
| **§7.4 P3** SnoopFilter directory-based | `ADR-CEP-04 §2` SharerTracker **6** 实现 |
| **§7.5 P3.5** JSON 端口路径打通 | 沿用 `06 §7` Python 拓扑 + ProtocolEngine 插件描述符 |
| **§7.6 P4** CHI 完整协议 | `ChiRnfAdapter` 完整实现(subset → full)|
| **§7.7 P5** IOMMU + 跨 vendor | **🟡 scope reduction 待签发独立 ADR**(CEP 5 协议族不覆盖 IOMMU 完整协议)|

> **章节号校准**:`06-bis §7.8` = "v0.3 总 KPI 调整 — 串行激活,并发 ≤ 1",**非阶段范围**(per oracle v0.4 B1 实证)。

### 8.3 后续演进 seam(per `ADR-CEP-NUMBER-MAP §2`)

| 编号 | 议题 | 阶段 |
|------|------|------|
| **CEP-07A** | 06-bis 既有产物处置(`coherence_bundles_tlm.hh` 创建时机 + `coherence_domains` JSON 字段)| Stage 1 前 |
| **CEP-08** | Ordering Point 可迁移性规则 | ✅ **v0.1 已起草 2026-10-21** | Stage 1~2 |
| **CEP-09** | TileLink-C Tree Tip 映射 + **多 VC 路由器仲裁 + VC 分配的**死锁自由性论证**义务**(per 调研 F18) | ✅ **v0.1 已起草 2026-10-21**(两段式:A 装配期无环判据 / B 运行时仲裁) | Stage 1~4 |
| **CEP-10** | 可观测性归属(横切 vs 顶层独立)| Stage 1 |
| **CEP-11** | 协议版本锁定(CHI / CXL / TileLink / NVLink / UALink 全族)| **Stage 1 前签发**(R2 缓解)|
| **CEP-12** | ProtocolEngine 插件能力映射表 schema | ✅ **v0.1 已起草 2026-10-21** | Stage 2 |
| **CEP-13** | 一致性域归属 | ✅ **v0.1 已起草 2026-10-21** | Stage 2 |
| **CEP-14** | Stub 可验证性合同测试 | Stage 1 |
| **CEP-15** | 与 CppTLM 现有 CacheTLM 对齐(A13)| Stage 1 |
| **CEP-16** | `06 §15.4` P2.0-P5 演进路线对应 | Stage 1 |
| **CEP-17** | Ruby-SLICC 协议族接入 + 协议私有状态边界(**已起草 v0.3**)| Stage 1 |
| **CEP-18** | 协议生成路线范围(SSP 描述 → 插件生成 vs 纯手写插件) | ✅ **v0.1 已起草 2026-10-21** | Stage 3 |
| **CEP-11** | 协议版本锁定(规范版本锁定表 = 唯一真源) | ✅ **v0.1 已起草 2026-10-21** | **Stage 1 前签发**(R2 缓解) |
| **CEP-14** | Stub 可验证性合同测试(C1~C10 + 负向断言) | ✅ **v0.1 已起草 2026-10-21** | Stage 0~1 |
| **CEP-15** | CppTLM CacheTLM 对齐边界 | ✅ **v0.1 已起草 2026-10-21** | Stage 1 前 |
| **CEP-16** | `06 §15.4` P2.0-P5 演进对应 | ✅ **v0.1 已起草 2026-10-21** | Stage 1 |
| **CEP-07A** | 06-bis 既有产物处置(7 项逐项) | ✅ **v0.1 已起草 2026-10-21** | Stage 0~2 |

**演进 seam 的外部证据锚点**(per 调研 v0.3,`docs/research/cep-coherence-protocol-space-survey.md`):
- **CEP-08** 需采纳 *Gen 族的"唯一序列化点"不变量 + "E 态静默升级"兼容性检查**;且 Ordering Point **不绑定"目录"这一物理实体**(论文 §9.3.4:总线上也可作为序列化点)
- **CEP-09** 需承载"**VC 分配须论证死锁自由性**"(论文 §9.3.1:VC 分配的目的不是 QoS 调优;源码 `ClassNetworkClassification.py` 已预留实现位并提示"**复用模型检查器特性**")
- **CEP-06** 需写入**实验规模上限**:*Gen 族死锁测试极端配置需 **1TB RAM + 数小时**(源码 `HeteroGen/README.md`)→ 不得承诺"任何配置都能穷尽验证"
- **CEP-12** 能力映射表**二维化**:协议族/实例 × 组合能力(concurrent / hierarchical / heterogeneous),并承载 `ordering_assumption`(**逐网络映射**,per 源码 `.pcc` 的 `Network { Ordered fwd; Unordered resp; ... }`)+ `consistency_labels`(per 决策 8)
- **CEP-13** 须采纳复合一致性公理 + "全局可见写"静态判据,并**显式声明"分层 + 异构组合可做但走人工声明 + 实验验证,不承诺自动化"**(per `ADR-CEP-17 §2 Decision 9`)

### 8.4 Kill / Replan 判据(per `objective-cep-platform §8.2`)

| 触发 | 处置 |
|------|------|
| **Kill** | Stage 0 验收发现 4 件套无法产出可比较数据 | 终止 CEP,归档 objective,回退 06-bis 路线 |
| **Pivot** | Stage 1 中期发现协议族选型需变 | §11 `scope-change` entry + 重排 §8.1 |
| **Replan** | 任一 Stage 延期 >2 季度,或全仓 Proposed 连续 2 季度无法为 CEP 腾 slot | §11 `deferral-rationale` entry + 重排季度列 + 评估拆 phase-11 |
| **Priority 仲裁** | CEP 与 phase-9 同时需唯一 slot | 默认 **phase-9 优先**(业务交付 > 探索平台)|

---


### 8.5 文档层治理不变量

**① 跨仓锚点的两类处置(⛔ 不可混用)**：

| 锚点类型 | 处置 | 理由 |
|---|---|---|
| **散文引用**(如对齐清单里的 `ADR-CEP-02:55`) | 改为**节号引用**(如 `ADR-CEP-02 §X`) | 无机器校验,纯给人看 ⇒ 行号漂移**无感知** |
| **机器锚点块**(`(file, line, symbol)` **三元校验**) | **保留行号不动** | 设计意图 = fail-loud tripwire(故意让漂移立刻炸);且「正文不改 + SU 只追加末尾」不变量下**追加永不移动既有行号** |

**② 治理不变量(强制)**:**凡在 ADR 既有行之前插入内容的编辑 = 立即破坏跨仓对齐锚点 = 禁止**。
⇒ ADR 的编辑**只允许**两种形态:**「正文就地澄清(零行数变化)」** 或 **「末尾追加 SU」**。

**③ 决策块计数口径**:**规范载体 = [`ADR-CEP-00`](../adr/ADR-CEP-00-platform-charter-and-governance.md) 的对应 Status Update §⑤**(治理不变量)⇒ 本节只作**镜像指针**,⛔ **不复述口径**(per 台账 Entry #338;该 ADR 另登记了「本口径与 `test/cep_adr_parser.hh` 的标题口径不一致」这一**已知待办**)。

## 9. Primary ADRs

| ADR | 决策主题 |
|-----|---------|
| [ADR-CEP-00](../adr/ADR-CEP-00-platform-charter-and-governance.md) | 跨仓治理 + 归口 + KPI 排队 + AGENTS.md:423 豁免 |
| [ADR-CEP-00A](../adr/ADR-CEP-00A-real-source-anchor-map.md) | 真源章节映射 + 14 条伪引清单 |
| [ADR-CEP-01](../adr/ADR-CEP-01-fabric-collective-plane.md) | Fabric Collective 旁路平面 + 完成域判别规则 |
| [ADR-CEP-02](../adr/ADR-CEP-02-coherence-barrier-semantics-clarification.md) | canonical 10 流清单 + barrier 流语义 |
| [ADR-CEP-03](../adr/ADR-CEP-03-fabric-collective-plane-internals.md) | Collective 内部接口 + SHARP R1-R5 + 跨平面契约 |
| [ADR-CEP-04](../adr/ADR-CEP-04-sharer-tracker-abstraction-redesign.md) | Sharer Tracker D-5 重构 + caps descriptor |
| [ADR-CEP-05](../adr/ADR-CEP-05-stub-cache-core-interface.md) | Stub Cache RN 投影 + 折叠映射表 + 10 条契约测试 |
| [ADR-CEP-06](../adr/ADR-CEP-06-experiment-protocol.md) | 实验输出 4 件套 + 13 必纳 metric |
| [ADR-CEP-07](../adr/ADR-CEP-07-simulation-and-integration-semantics.md) | simulation_mode + ModuleFactory 真实注册 + Null 实现 |
| [ADR-CEP-NUMBER-MAP](../adr/ADR-CEP-NUMBER-MAP.md) | CEP-07A ~ CEP-16 编号预分配 + 命名空间分离 |
| [ADR-CEP-17](../adr/ADR-CEP-17-ruby-slicc-protocol-family.md) | Ruby-SLICC 协议族接入 + 协议私有状态边界(token / 瞬态态)+ 学术协议族 + 组合承诺边界 |
| [ADR-CEP-08](../adr/ADR-CEP-08-ordering-point-portability.md) | Ordering Point 定义 + 可迁移性三判据 + E 态静默升级检查 + 排序假设面边界 |
| [ADR-CEP-09](../adr/ADR-CEP-09-multi-vc-arbitration-and-deadlock-freedom.md) | 通道依赖图无环判据(装配期)+ 多 VC 仲裁(运行时),两段式 |
| [ADR-CEP-12](../adr/ADR-CEP-12-protocol-engine-capability-map.md) | 协议实例能力 / 前提假设 / 组合能力的结构化声明 schema |
| [ADR-CEP-13](../adr/ADR-CEP-13-coherence-domain-ownership.md) | 一致性域划界 + 跨域组合判据(复合一致性 / 域可见写 / 桥接粒度)+ 组合承诺边界 |
| [ADR-CEP-18](../adr/ADR-CEP-18-protocol-generation-scope.md) | 协议生产路线边界(纯手写插件)+ 竞合定位 + 引入生成路线的切换判据 |
| [ADR-CEP-11](../adr/ADR-CEP-11-protocol-version-locking.md) | 规范版本锁定表(唯一真源)+ 升级三路径 + 装配期校验 |
| [ADR-CEP-14](../adr/ADR-CEP-14-stub-contract-tests.md) | Stub 合同测试边界 + C1~C10 清单 + **负向断言** + 组合接缝两阶段 |
| [ADR-CEP-15](../adr/ADR-CEP-15-cachetlm-alignment.md) | 与既有 `CacheTLM` 的边界(共存不替换)+ 冻结面 + adapter 未来路径 |
| [ADR-CEP-16](../adr/ADR-CEP-16-06-evolution-route-mapping.md) | `06 §15.4` P2.0~P5 → CEP Stage 逐项映射 + P6 显式排除 |
| [ADR-CEP-07A](../adr/ADR-CEP-07A-06bis-artifact-disposition.md) | 06-bis 7 项产物逐项处置 + **协议泄漏通用禁令** |

---

## 10. References

- **真源 1**:
  - [`01-hybrid-architecture-v2.1.md`](01-hybrid-architecture-v2.1.md) v2.1.10 §1.1(6 层 L1-L6 仿真层)
  - [`06-inter-module-network.md`](06-inter-module-network.md) v0.4(模块互联网络 + Bundle 二分类)
  - [`06-bis-coherence-as-network-extension.md`](06-bis-coherence-as-network-extension.md) v0.3(将被 supersede)
- **真源 3**:`docs/adr/ADR-CEP-*.md` 10 份 + `docs/adr/ADR-DGPU-06/08/09/11/12` + `docs-archived/adr/ADR-X.1-transaction-id.md`（已归档）
- **路线图**:`.rddf/roadmap/phases/phase-10.md` + `.rddf/roadmap/objectives/obj-cep-platform.md` + `.rddf/improvements/cpptlm-cep-umbrella.md`
- **跨仓(ArchForge)**:`09-coherence-protocol.md` + `microarchitecture/coherence-{protocol,bridge,domain}.md`(仅引用,**0 改**)
- **代码真源**:
  - `include/core/module_factory.hh:122`(`registerObject<T>`)/ `:135`(`is_base_of_v<SimModule, T>` 断言)
  - `include/modules_cluster.hh:41-105`(`REGISTER_MODULE(T)`)/ `include/modules.hh:30`(`REGISTER_OBJECT` 无参)/ `include/chstream_register.hh:50`(`REGISTER_CHSTREAM` 无参)
  - `include/core/chstream_module.hh:73`(`advance_cycle()`)
  - `include/bundles/noc_bundles_tlm.hh:38`(`vc_id` 0-3)/ `:39`(`flit_type`)/ `:45`(`flit_category` 注释)/ `:60-62`(`CATEGORY_REQUEST/RESPONSE/CREDIT`)
  - `include/bundles/cpphdl_types.hh`(`BUNDLE_FIELD_WIDTH` 编译期锁)
- **调研附属**:
  - [`docs/research/cep-coherence-protocol-space-survey.md`](../research/cep-coherence-protocol-space-survey.md) **v0.4**(CEP 协议空间调研:ArchForge 09 + gem5 Ruby + *Gen 算法族**PDF 原文级 + 源码级**;含 28 条发现 F1~F28,**经 Oracle 独立架构复审**)
  - `docs/research/gem5-ruby-protocol-bridge-survey.md` + `gem5-messagebuffer-network-interface.md` + `gem5-garnet-network-survey.md` + `gem5-soc-survey.md`

---

## 11. Gap → 实现状态映射

> **本节已迁出**(per 台账 Entry #333 架构文档治理):
> 落地状态的唯一真源 = **`objective-cep-platform §4.0` 排队总表**(队列位状态)+ **`objective-cep-platform §4.0-a` 协议实例状态表**(实例级状态)+ **`objective-cep-platform §11` 决策台账**(残余缺口与欠账登记)。
>
> **架构文档不承载实施状态** —— 本节原表(能力 → 实现状态 → 承接 change)是**实施视图**,不属于蓝图。
> 能力清单本身仍在 **§2 / §3 / §5.1** 定义,本节不重复。
## §附录 · Status Update 2026-10-28(第八则 · per 台账 Entry #88 —— JSON 装配连通性落地 + `INV-CEP-07-IC4` 闭合 + egress 通道语义登记)

> ⛔ **决策正文见 [`ADR-CEP-19`**](../adr/ADR-CEP-19-cohif-carrier-and-protocol-bridge.md)的对应 Status Update**(egress 通道语义 / JSON 装配连通性 / 钩子死→活)。
> 本节原为实施状态登记,per 台账 Entry #333 架构文档治理已移除;**状态见 `objective-cep-platform §4.0` / `§4.0-a` / `§11`**。

## 附录 · Status Update 2026-10-29(第十二则 · per 台账 Entry #96 —— 队列 #9 的 R-1 裁决落地)

> ⛔ **决策正文见 [`ADR-CEP-04`**](../adr/ADR-CEP-04-sharer-tracker-abstraction-redesign.md)的对应 Status Update**(`HierarchicalDirectory` 第 6 种 SharerTracker 实现 / R-1 裁决)。
> 本节原为实施状态登记,per 台账 Entry #333 架构文档治理已移除;**状态见 `objective-cep-platform §4.0` / `§4.0-a` / `§11`**。

## 附录 · Status Update 2026-10-30(第十六则 · per 台账 Entry #106 —— **S1-3 触发后的真实义务**结论)
> **收口指针**(per 台账 **Entry #339**):① **SLICC 式备选重评**结论(维持 per-network 嵌套形态)+ 触发条件集合 → **`ADR-CEP-12` 的 `Status Update 2026-11-11` ①**;备选的**选项对比表**原文 → `ADR-CEP-12 §8.4`(未改动);
> 　⚠️ **该对比表缺失的一格**(oracle 复核补回):**C-4 双向映射** —— 现行形态 = **两段(声明 + fabric),判据已闭合**(SLICC 侧为三段;`ADR-CEP-12 §8.4` 只载 SLICC 侧优点);
> ② 「承接项 2」滚动复核(第 2 次)→ **台账 `objective-cep-platform §9.4` ②**;③ 残余风险(R-1 / R-3 / 残留 A / 残留 C / E-1~E-6)**不得写成「已消除」** → **`Entry #106 §⑤`** + **台账 `§9.4` ③**;
> ④ 残余风险的另一半(按档批量 14 格证据强度弱于逐格 / 写回事实在 4 值 `perm` 上不可分辨)→ **台账 `§9.4` ③** + **`Entry #105` 的相关小节**(⛔ **不是** `Entry #105 §③` —— 那节是「计划外冻结面事实 + 3 条假绿来源」)。
> ⛔ 本则原文不回改;**段内锚点**(一 / 二 / 三)以本指针的对应条目为准。

## Status Update(2026-11-01,per 台账 Entry #131)—— §5.1.1 **CXL 行**的措辞对齐(裁决 ③⑦)+ `cxl_2_0` 实例登记
> **收口指针**(per 台账 **Entry #339**):① CXL 2.0 行的两处措辞冲突的**裁决依据** → **`ADR-CEP-11` 的 `Status Update(2026-11-01,per 台账 Entry #122)` 的 ③ 与 ⑦**(真源 3 权威);
> 　⚠️ **诚实边界**:正文 §5.1.1 的该行**仍保留未订正原措辞**(实体 = [`cep/protocol-engine.md`](cep/protocol-engine.md) §5.1.1 的 CXL 2.0 行)⇒ **措辞对齐是未结义务**,见台账 **`Entry #126 ⑥`**(⛔ 不得读作「已对齐」);
> ② 协议族计数不变(6 族 / 8 实例)→ **正文 §5.1.1**;
> ③ `cxl_2_0` 实例登记 + ④ 后果 / 代价(实施状态)→ **台账 `objective-cep-platform §4.0-a` 协议实例状态表** + **Entry #131**。
> ⛔ 本则原文不回改;**段内锚点**(①~④)以本指针的对应条目为准。

## Status Update(2026-11-02,per 台账 Entry #154)—— §5.1.1 / §5.4 / §11 的 **5 处口径订正** + **对称模式的 adapter 形态裁决**
> **收口指针**(per 台账 **Entry #339**):① 事实复核(公开来源核对;S4 = *An Introduction to the CXL Interconnect*,ACM CSUR 2024)→ **[`docs/research/2026-11-02-cep-cxl-dcoh-symmetric-anchor-summary.md`](../research/2026-11-02-cep-cxl-dcoh-symmetric-anchor-summary.md)**(未改动);
> ② 正文订正 6 处 → **正文 §5.1.1**(实体 = `cep/protocol-engine.md` §5.1.1)+ **正文 §3.1 的流清单表**(实体 = [`cep/coherence-interface.md`](cep/coherence-interface.md) §3.1 第 7 行 `back_invalidate` —— `BISnp` 方向订正在此,⛔ **不是** §5.4;§5.4 是 Bundle 约束);
> ③ **对称模式的 adapter 形态裁决**(A = 独立载体 `CxlDcohAdapter`,⛔ 不扩 `CxlCacheAdapter`)→ **`include/tlm_legacy/cep/cxl_dcoh_adapter.hh` 头注释「⚠️ 为什么是独立 adapter」**(逐字给出 B / C 的否决理由:载体选择逻辑 ⇒ 破坏结构性保证)+ **台账 `Entry #154` ① 表行 4**;⚠️ `ADR-CEP-04` 的 `Status Update(2026-11-02)` 承载的是**聚合点二元**裁决(同 Entry #154 ① 表行 1),⛔ **不是**本项;
> ④ 后果 / 代价 + ⑤ Verification(8 项)→ **台账 `objective-cep-platform §11`** + **`Entry #167 §③`**。
> ⛔ 本则原文不回改;**段内锚点**(①~⑤)以本指针的对应条目为准。

## Status Update 2026-11-04 —— Stage 3 收口的 **5 项架构级裁决**(B3 口径拆分 · 3 项声明假设处置 · `FullMapDirectory` 触发条件 · 跨仓锚点治理不变量 · MOESI-GPU 形态登记)
> **收口指针**(per 台账 **Entry #339**):① DoD B3「一词两义」拆两行 + **⛔ 防自伪条款** → **台账 `objective-cep-platform §6.2`**(⚠️ 本条 ① 的**现行载体**即该节 —— 台账 `§6.2` 引用「`07 号` SU 2026-11-04 ①」时请按本行解析,避免绕圈);
> ② 声明层 3 项建模假设处置 → **`ADR-CEP-12` 的 `Status Update 2026-11-11` ②**(⚠️ 该 SU 的**实测口径已更正**:分母 = **8 实例** · `writeback` 是 **`flow_support`** 成员 · `combination_capabilities` 三维全 true = **7/8**);
> ③ `FullMapDirectory` 的显式触发条件 → **`Entry #215` ① 表行 ⑤**(裁决)+ **`Entry #216` ① 表行 ⑤**(落地,载体 `include/tlm_legacy/cep/sharer_tracker.hh`)+ **台账 `§11`**;⚠️ ⛔ 不是 `Entry #215` 顶层 `**⑤ 关联**`;
> ④ 跨仓锚点治理不变量(散文引用节号化 / 机器锚点保留行号 / ADR 编辑禁令)→ **`ADR-CEP-00A` 的 `Status Update 2026-11-11` ①**;
> ⑤ `MoesiGpuProtocolEngine` 形态限制 → **`ADR-CEP-12` 的 `Status Update 2026-11-11` ③**(⚠️ 该 SU 的**实测口径已更正**:11 个 `override` = 10 流回调 + 1 析构 · `on_address_resolve` 另写 home_node · **已注册** + **已有 JSON 拓扑**);
> ⑥ Verification 的**两条未勾项** → 已分别由 **台账 `§6.2`**(B3 未达成部分的触发条件)与 **`Entry #216` ① 表行 ②** 闭合。
> ⛔ 本则原文不回改;**段内锚点**(①~⑥)以本指针的对应条目为准。

## Status Update 2026-11-04(#2)—— 实验输出契约的**可执行化**(C1)+ ADR 一决策一文档化的**残留登记与触发条件**(C2)
> **收口指针**(per 台账 **Entry #339**):① C1 实验输出契约可执行化 → **`ADR-CEP-06` 的 `Status Update 2026-11-04(#1)`**(决策 4 / 决策 5 的可执行化裁决);
> ② 决策块计数口径 → **`ADR-CEP-00` 的 `Status Update 2026-11-11` §⑤**(**规范载体**;⚠️ 该 SU 自陈本计数口径与 `test/cep_adr_parser.hh` 的标题口径**不一致**,为已登记待办);
> ③ C2「一决策一文档化」残留 + T1 / T2 / T3 可判定触发条件 + D1 预定义路径 → **`ADR-CEP-00` 的 `Status Update 2026-11-11` ①~④**;
> 　⚠️ **该处 D0 堵法 ③ 的「理由」原文补回**(oracle 复核发现无归宿):**「触发时反正要动它们,现在加只是多 3 次冻结基线重算,零收益」**;
> 　⚠️ **D0 堵法 ② 的机器检查尚未落地**(`ADR-CEP-00` 同 SU 已登记为待办),且其原始规格是「断言 **`07 号`** 含 3 份 ADR 的残留登记 + 3 条触发条件」⇒ **收口后该规格必假**,实现时须改指 **`ADR-CEP-00` 的 `Status Update 2026-11-11` ①~④**;
> ④ 正文勘误指针表 → **`ADR-CEP-06` 的 `Status Update 2026-11-04(#1)` §⑥** + **台账 `Entry #218`**;
> ⑤ Verification → **台账 `objective-cep-platform §11`**。
> ⛔ 本则原文不回改;**段内锚点**(①~⑤)以本指针的对应条目为准。

## Status Update(2026-11-06,per 台账 Entry #238)—— 「转移表真源」的**判定式(T1–T4)** + **TileLink-C 阻塞解除** + 逐族重判

> **收口指针**(per 台账 **Entry #339**):② 判定式 **T1–T4** + ⑤ T3 普查三要素 → **正文 §5.1.5**(实体 = [`cep/protocol-engine.md`](cep/protocol-engine.md) §5.1.5,per 批 2);
> ① 根因 + ③ 逐族重判(达成度与闸评估分列)+ ④ TileLink-C 阻塞解除 → **台账 `objective-cep-platform §4.0-a` / `§11`** + **Entry #238**;
> ⑥ 后果 / 代价 + ⑦ Verification → **台账 `objective-cep-platform §11`**。
> ⛔ 本则原文不回改;**段内锚点**(①~⑦)以本指针的对应条目为准。

## Status Update(2026-11-06 · 四,per 台账 Entry #249)—— 「转移表真源」的**来源效力**与 **B3b 计入口径**
> **收口指针**(per 台账 **Entry #339**;⚠️ 本则的 **`D-1` / `D-2` / `D-3` / `D-4` 标签被全仓 ≥14 处引用**(台账 / ADR / improvements / specs),⛔ 故在指针中**逐条保留标签** —— 否则这些引用在 07 号内全部落空):
> ⓿ 范围 + ① 问题 + ③ 判据纪律 → **正文 §5.1.5**(实体 = [`cep/protocol-engine.md`](cep/protocol-engine.md) §5.1.5);
> ② 裁决 = **`D-1` 来源效力分档** → **正文 §5.1.5**(⚠️ 该分档原判为 **A 类**,经裁定表 §十二 ② **修订为 E 类** ⇒ ⛔ **不落 ADR**);
> 　· **`D-2` 两轴达成 + 载体形态分类** → **正文 §5.1.5** + **`Entry #257` ②**(命题切分 + 载体覆盖账 + carve-out + 例外);
> 　· **`D-3` 逐族终态** → **台账 `objective-cep-platform §6.2` 的 B3b-1 / B3b-2** + **`Entry #249` ①**;
> 　· **`D-4` 升级路径(4 条)** → **`Entry #249` ①** + **`Entry #238` ⑤**(reason / trigger_condition / ledger_entry 三字段);
> ④ 对 DoD 的影响(**五选项 甲~戊**)→ **`Entry #249` ⑤**;⑤ 后果 / 代价 + ⑥ Verification → **台账 `§6.2` / `§11`**。
> ⛔ 本则原文不回改;**段内锚点**(⓿~⑥ 与 `D-N`)以本指针的对应条目为准。

## Status Update(2026-11-06 · 五,per 台账 Entry #257)—— D-1「来源效力」的**机器可判落地回填**(命题范围收窄 + 载体覆盖账 + D-4 ③/④ 回填)
> **收口指针**(per 台账 **Entry #339**):① D-1 诚实声明的收窄 + ② 载体**来源类型**的落地映射 + ③ `CellKind::Free` 的落地与边界 → **正文 §5.1.5**(实体 = `cep/protocol-engine.md` §5.1.5)的**分档表 / 域边界 / carve-out**;
> 　⚠️ **§5.1.5 不含的明细在本则的台账登记里** → **`Entry #257` ②**:**命题切分表**(2 条可机器判 + 4 条人工判定)· **载体覆盖账**(4 已接入 / 1 N/A / 2 未接入)· `CellKind::Free` 的**覆盖率口径**(真实格 = 0);
> 　· **机器载体** = `include/tlm_legacy/cep/source_registry.hh` + `sources.json`;④ 契约面登记 + ⑤ D-4 回填与 B3b 两域记账 + ⑥ Verification → **台账 `§4.0-a` / `§6.2` / `§11`** + **`Entry #257`**。
> ⛔ 本则原文不回改;**段内锚点**(⓿~⑥)以本指针的对应条目为准。

## Status Update(2026-11-07 · 八,per 台账 Entry #282)—— **G1~G3 的 4 条待裁决点裁定**(architect)+ G1 形态修正为「组合式 wrapper」

> ⛔ **决策正文见 [`ADR-CEP-19`**](../adr/ADR-CEP-19-cohif-carrier-and-protocol-bridge.md)的对应 Status Update**(G1~G3 的 4 条待裁决点裁定 / 组合式 wrapper 形态修正)。
> 本节原为实施状态登记,per 台账 Entry #333 架构文档治理已移除;**状态见 `objective-cep-platform §4.0` / `§4.0-a` / `§11`**。

## Status Update(2026-11-08 · 十一,per 台账 Entry #288)—— **「Core·TrafficGen 主干」的架构决策登记**(10 条统一)+ 实施前**不得宣称已落地**
> **收口指针**(per 台账 **Entry #339**):① 决策登记 **`D-0` ~ `D-10`** 中**改变架构约束者**(**ASM-1 / 3 / 4 / 7 / 8 / 9**)→ **`ADR-CEP-19` 的 `Status Update 2026-11-11`**;
> 　· 其余 5 条由该 ADR 的**既有 SU** 承载:**D-0**(完成者角色)→ 其 `Status Update(2026-11-08 · 二)` ③;`D-2`(命中路径回响应)· `D-5`(两拓扑并存)· `D-6`(冻结 spec MODIFIES)→ 其既有 SU 对应项;`D-10`(计数纪律)→ 其 `Status Update(2026-11-08)` 的逐字禁令句;
> ①-b 「经网络」的**定义钉死** → **正文 §6.3.1**(实体 = [`cep/fabric-transport.md`](cep/fabric-transport.md) §6.3.1);
> ①-c 桥挂载结构裁定 + 拓扑 B 的如实命名 → **`ADR-CEP-19` 的 `Status Update(2026-11-08 · 二)`**;
> ② 实施前的文档纪律(⛔ 不得预先宣称)→ **`ADR-CEP-19` 的 `Status Update 2026-11-11` ②**;③ 计数纪律 → **`ADR-CEP-19` 的 `Status Update(2026-11-08)` 的逐字禁令句**;
> ④ 冻结面清单与两条授权链的分离 + ⑤ Verification → **台账 `objective-cep-platform §11`** + **`Entry #288` / `#291` / `#292`**。
> ⛔ 本则原文不回改;**段内锚点**(①~⑤)以本指针的对应条目为准。

## Status Update(2026-11-08 · 十二,per 台账 Entry #292)—— **4 项决策面勘误与补充**(D-0 定位改写 / `:71` 撤销理由 / 状态追认 / 拓扑分档判据 **J-9**)
> **收口指针**(per 台账 **Entry #339**):① 勘误与补充总表(4 条,**F-01 / F-04 / F-05 / F-11**)→ **台账 `Entry #292` ① 表** + **`ADR-CEP-19` 的 `Status Update(2026-11-08 · 二)` ①~④**;其中 **F-11 的 J-9 子项** → **正文 §6.3.1**(实体 = `cep/fabric-transport.md` §6.3.1);
> ② `D-0` 行**逐字更正**(⛔ 原 `D-0` 行原文保留)→ **`ADR-CEP-19` 的 `Status Update(2026-11-08 · 二)` ③**(逐字更正对照表 + 防误读句);⚠️ ⛔ **不是** `Status Update 2026-11-11` —— 该 SU 自陈 **ASM-0 由既有 SU 覆盖、不重复**;
> ③ 拓扑分档:**「A 必须零延迟」的理由 + `J-9` 拓扑分档判据** → **正文 §6.3.1**;
> ④ 声明面落点二选一 → **已由 `Status Update(2026-11-08 · 十三)` 裁定(= 甲)**;
> ⑤ 防误读句(逐字)+ ⑥ Verification → **台账 `objective-cep-platform §11`** + **`Entry #292` / `#293`**。
> ⛔ 本则原文不回改;**段内锚点**(①~⑥)以本指针的对应条目为准。

## Status Update(2026-11-08 · 十三,per 台账 Entry #293)—— **声明面落点裁定回填**(= **甲**)+ **D-9 元数据字段增补**(F-12)

> ⛔ **决策正文见 [`ADR-CEP-06`**](../adr/ADR-CEP-06-experiment-protocol.md)的对应 Status Update**(声明面落点裁定(= 甲)+ D-9 元数据字段增补)。
> 本节原为实施状态登记,per 台账 Entry #333 架构文档治理已移除;**状态见 `objective-cep-platform §4.0` / `§4.0-a` / `§11`**。

## Status Update(2026-11-08 · 十四,per 台账 Entry #295)—— **F-08 残余裁定**(索引**移到文末** + 新纪律 + 具名闸)+ **retention 裁定 = 丙**(指针)

> ⛔ **决策正文见 [`ADR-CEP-06`**](../adr/ADR-CEP-06-experiment-protocol.md)的对应 Status Update**(F-08 残余裁定(索引移到文末 + 新纪律 + 具名闸)/ retention = 丙)。
> 本节原为实施状态登记,per 台账 Entry #333 架构文档治理已移除;**状态见 `objective-cep-platform §4.0` / `§4.0-a` / `§11`**。

## 12. CEP 使用手册(Stage 4+ 维护态交接)

> **本节已迁出**(per 台账 Entry #333 架构文档治理 + 用户裁决 B):
> 全文见 [`docs/guide/cep-usage.md`](../guide/cep-usage.md) —— 10 分钟上手 / 载体地图 / 新增协议族标准流程 / 实验 4 件套跑法 / 闸清单 / 冻结面五步授权链 / DoD 读法 / 未结义务清单。
>
> **本节在架构文档中只保留入口指针** —— 操作步骤不属架构蓝图(per `AGENTS.md §DOC HYGIENE` 真源原则)。
> ⚠️ **本标题保留「CEP 使用手册」字样** —— `objective-cep-platform §8.3` ④ 的判定命令 `grep -rln "CEP 使用手册"` 依赖它(per 台账 Entry #334 ②)。


> 📌 **维护态的 B3b-2 判定规则**(per 台账 **Entry #384** / MUST-FIX-3 ⑥):真源 = `test/cep_b3b2_deferrals.json` + 闸 `scripts/test/cep_b3b2_deferral_check.sh`;⛔ **本文件不复写规则**(只写指针 ⇒ 避免第二权威源)。
## Status Update 2026-11-12(per 台账 Entry #363)—— **R-c 机器检查已落地**(D0 堵法 ② 兑现)+ 收口指针改指新闸

> **性质**:本则**追加**于本文件 `## §末 文档索引` **之前**(per 该索引的新纪律:「此后**新增段落 SHALL 插在本索引之前** ⇒ 新增内容永不使既有 `path:line` 锚点位移」)⇒ **本索引区整体后移**,既有正文锚点**不位移**。
> ⛔ 本则**不改**本文件任何既有正文 / 既有 Status Update 段(append-only)。

**① 逐字更正上一则(:501)的当前态**

`:501` 原文(**保留为历史**,不回改)写:「⚠️ **D0 堵法 ② 的机器检查尚未落地**(`ADR-CEP-00` 同 SU 已登记为待办),且其原始规格是「断言 **`07 号`** 含 3 份 ADR 的残留登记 + 3 条触发条件」⇒ **收口后该规格必假**,实现时须改指 **`ADR-CEP-00` 的 `Status Update 2026-11-11` ①~④**」。

⇒ **自本则起**:

1. 「**尚未落地**」**已失效** —— D0 堵法 ② 的机器检查**已于 2026-11-12 落地**(载体见 ②);该句**仅作历史叙述保留**;
2. 规格「断言 `07 号` 含 3 份 ADR 的残留登记 + 3 条触发条件」**确已必假** —— 实现按当时裁决**改指 `ADR-CEP-00`**;**现行实现口径** = `ADR-CEP-00` 的 `## Status Update 2026-11-12`(取代声明 + 三值换算表 + `### ⑥` 重述块)+ 闸 `scripts/test/cep_decision_block_check.{sh,py}`。

**② 落地载体(指针改指)**

| 段 | 载体 | 判据 | 期望值来源 |
|---|---|---|---|
| **R-c** | `scripts/test/cep_decision_block_check.py` | 双向对账:正向(三份精确 basename + **无同号拆出件**)+ 反向(`ADR-CEP-00` 的 `### ⑥` 重述块)+ 触发条件表可解析性(4 类) | **闸内源码常量** |
| **R-d** | 同上 | 23 份 ADR 的 §2 决策块计数**逐份** == 快照(`test/cep_decision_block_snapshot.json` · 23 键 + `total`=131) | **闸外快照** |

⇒ 决策块计数口径的**规范载体** = `ADR-CEP-00` 的 `## Status Update 2026-11-12`(§⑤ 的「唯一规范载体」地位由该 SU 继承,§⑤ 文本**保留为历史**);**canonical 实现** = 上述闸的 Python 实现。

**③ 诚实边界**

- 本则**只登记落地状态**,⛔ 不改本文件的架构蓝图(G1「07 号 只放蓝图、状态迁台账 / ADR」被**轻度偏离** —— 权衡结果:「**入口不撒谎**」压过「蓝图不放状态」,per Entry #361 ③ D-7)。
- 本则**新增内容不位移内容锚**;索引区整体后移 ⇒ 本文件的**既有锚点债**(如 `:684` 早已越界、其内容已删,per 台账 `obj §18761`)**不在** C3 修。
- R-c 闸只验「**引用良形 + 被指物存在**」,⛔ **不验**「被指物真实现了该判定」;**新编号拆出件不在 R-c 覆盖内**(由 `cep_adr_structural_check.sh` 的分区完整性 + `ADR-CEP-00 §3` supersede 表兜底)。

**关联**:台账 **Entry #363** / **#364** · **`ADR-CEP-00` 的 `Status Update 2026-11-12`** · change `cpptlm-cep-invariant-gate-teeth` · `scripts/test/cep_decision_block_check.{sh,py}`

## Status Update 2026-11-13(per 台账 Entry #373)—— **DoD 读法口径订正**(MUST-FIX-1 = Stage 4+ 准入按事件 · MUST-FIX-2 = 禁令作用域重裁)

> **性质**:本则**追加**于 `## §末 文档索引` **之前**(per 该索引的新纪律)⇒ 索引区整体后移,既有正文锚点**不位移**。⛔ 本则**不改**本文件任何既有正文 / 既有 Status Update 段(append-only)。
> **定位**:**DoD 读法口径的唯一权威声明处**(per 台账 `Entry #332` ⑧ 的 MUST-FIX-1 / MUST-FIX-2)。现行登记口径 = 口径 ②(挂起);口径 ④ **未 ratify** ⇒ 本则**不改变**其生效状态。

**① Stage 4+ 准入按「事件」认定(per MUST-FIX-1)**

- **准入条件** = 台账 `objective-cep-platform` 的 §4.5 **实质条件**:队列 **#14**(`cpptlm-cep-ualink-inc`)完成归档。
- **实测**:该条件已于 **2026-11-04** 满足(两段式归档均完成)⇒ 本则**追认** Stage 4+ 维护态已进入;⛔ 不得读作「提前进入」。
- **派生日历值**:台账 `objective-cep-platform` 的 §4.6 与 §4.5 标题中的季度值 = 「2026-Q4 起算 × 串行 14 季度」的**算术派生值**,**已失去现行性**;⛔ 本则**不改写**该等值(排期值订正归 A2),读法一律以本条**事件**为准。

**② 禁令作用域重裁(per MUST-FIX-2;本则为唯一权威定义)**

- **作用域(唯一权威定义)**:⛔ 禁止的形态 = 「**不带 N/M 分解与逐族锚点的 ✅**」(即把 B3b-2 整体登记为达成而不给 N/M 分解与逐族机器可查锚点);**N = 0 时一律 ⏭,永不 ✅**;原「整行改写为已达成」读法仅在**三条件同时成立**时适用 —— N ≥ 1 且带**完整 N/M 分解 + 逐族锚点**的登记形态 ⛔ **不适用**该禁令。
- **不放松项**:本则**不改变** B3b-2 的计数(仍 **0/4 ⏭**)、**不缩**任何分母、**不使** N = 0 时的「一律 ⏭」有任何例外。

**③ 禁令句的现行效力(逐字片段引用,⛔ 非整行复制)**

- 台账 `objective-cep-platform` 的 §6.2 禁令行原文(片段):「⛔ **B3b-2 不得改写为「已达成」**」—— 该禁令**继续有效**;其**作用域**已由本则 ② 唯一化为「**不带 N/M 分解与逐族锚点的 ✅**」⇒ N ≥ 1 且带完整 N/M 分解 + 逐族锚点的登记形态**不适用**该禁令,其余情形一律仍受其约束。
- ⛔ 台账 `objective-cep-platform` 的 §6.2 禁令行**逐字保留**(append-only);本则只以**子 bullet** 追加取代指针。

**④ 选项丁否决的适用结果(per MUST-FIX-2;⛔ 不回改五选项表)**

- **丁否决的适用结果登记(per 台账 `Entry #332` ⑦;⛔ 不回改 `Entry #249` ⑤ 的五选项表)**:丁 = 「B2 形态:6/6 = 2 有引擎 + 4 授权⏭」,否决理由 = 「把外部许可条件计入 DoD 达成」;口径 ④(N ≥ 1 + M 授权⏭)与丁**同型** ⇒ 适用结果 = **丁的否决对口径 ④ 继续有效**,其约束形态已由本则 ② 收敛(N = 0 时一律 ⏭;N ≥ 1 须带完整 N/M 分解 + 逐族锚点);⛔ 本则**不**使口径 ④ 生效(仍受 ratify 门约束)。

**⑤ 取代指针(单向闭合;⛔ 本则不复写他处文本)**

| 载体 | 关系 |
|---|---|
| `docs/guide/cep-usage.md` 的「四条禁写」第 3 条 | 其作用域**指向本则 ②**;⛔ 该行不复写作用域正文,其原「口径 ④ 本体新 SU」悬空指针**已由本则取代** |
| 台账 `objective-cep-platform` 的 §6.2 禁令行 | 其**作用域**与**适用结果**分别由本则 ② / ④ 承载;原行**逐字保留** |
| 台账 `objective-cep-platform` 的 §4.5 / §4.6 | 其**准入读法**由本则 ① 承载;季度值**逐字保留**、只作历史派生值 |

> **诚实边界**:本则只声明**读法**(文本形态与作用域),⛔ 不改变任何计数 / 分母 / 闸的期望值;闸 `scripts/test/cep_dod_reading_check.sh` 只验「整行唯一 + 作用域三要素 + 指针目标存在」,**不验**读者是否按该读法理解;⛔ 本则**不使**口径 ④ 生效。

**关联**:台账 `Entry #373` / `#332` / `#340` / `#359` · change `cpptlm-cep-dod-reading-consistency` · 闸 `scripts/test/cep_dod_reading_check.sh`

## 附录 · Status Update 2026-11-13(拓扑级 IC3 通过态 · per 台账 Entry #396 + #397)—— 拓扑级「全绿 run」的**证据面登记**

> **性质**:纯**追加 SU**(append-only)。⛔ 不改本文件正文与任何既有 SU —— **逐字保留不回改**;⛔ 新增 invariant 数 = **0**。
> **关联**:change `cpptlm-cep-full-green-run-evidence`(A4 / A5 已落地)· 台账 **Entry #396**(7 字段 + 口径)· **#397**(A6 授权与落盘清单)· **#394**(立项)· `ADR-CEP-19` 新 SU · `ADR-CEP-06` 新 SU · `ADR-CEP-19` ASM-8 ①

### ① 事实(实测)

| 项 | 值 |
|---|---|
| run | `experimental/run-20261113-151310-cep-full-green/`(`run_id = cep-full-green-2026-11-13`) |
| 绑定 | `hypothesis_id = "h3"` · `topology_tag = "A"`(per `ADR-CEP-19` ASM-8 ①:拓扑级 run 须绑定 H3 —— 唯一「双违例类均须实测」的已登记行) |
| 两违例类 | `deadlock_violations = 0` · `memory_violations = 0`(**均实测**;`swmr = 0` / `data_value = 0`) |
| IC3 | **`✓ 通过`** —— `report.html` 逐字渲染「✓ 一致性闸门通过」;`render_report.py --check` 走**通过**分支(⛔ 非「不适用」)rc=0 |
| 样本活性见证 | `observation_keys.memory_ops_checked_addrs` = **20 个去重地址**(被检测器观测过的内存操作样本) |
| `not-collected` | {`collective_stalls`, `directory_misses`} ⊆ H3 `out_of_scope` ⇒ **无越界** |
| 入库 | retention **丙**:仅 `metrics.json` + `simulation_config.json`;`trace.h5` / `report.html` 运行期齐备但**不入库** |

### ② 与既有「不承载全绿 run」陈述的关系(逐处)

⛔ **本文件当前并无**「不承载全绿 run / IC3 = ⚪ 不适用」的陈述可取代 ⇒ 本则是**新增**该档位的事实,而非取代。真正持有该陈述的载体与其处置:

| 载体 | 处置 |
|---|---|
| `ADR-CEP-19` **SU 2026-11-09 · 一 ②**「⚠️『全绿』未达成(残余)」 | ⇒ 由 `ADR-CEP-19` 的新 SU **取代**(原文逐字保留) |
| `docs/guide/cep-usage.md` §12.8「⚠️ **至今未闭合**」 | ⇒ **已改**(per 台账 Entry #396 同批) |
| `configs/cep_chi_rnf_e2e_a.json` 的 `description` | ⇒ **已改**(同上) |

⚠️ **指针漂移(登记为残余)**:仓内多处引用的「**`07 号` SU · 十五 ①**」/「**`07 号` SU · 十六 ①**」在**本文件当前不可解析**(实测 `grep "十五"` **0 命中**;本文件 17 则 SU 的**索引 B 序号**与标题内「则 / ·N」标签**互不对应**)⇒ 本则一律使用**可解析锚点**(标题文本 + 台账 Entry + run 目录)⇒ ⛔ 存量外部引用**不在本次改写**(范围外)。

### ③ ⚠️ 口径限定(⛔ 随任何引用重复)

1. 本装置**无 sharer 语义**(无 directory / sharer tracker)⇒ **SWMR 违例结构上不可达**;
2. `TrafficGenTLM` 写数据**恒 0** + home 回程只回显 ⇒ **无版本语义** ⇒ data-value 检查**无判别力**;
3. ⇒ 该 0 是「**本装置无该形态**」的 0,⛔ **不得**表述为「已证明协议层无违例」,⛔ **不得**称「检测力已证」,⛔ **不得**与 B4 装置(三负控 + 耦合探针)证据**等同**;
4. **一次通过态实例 ≠**「所有协议族 / 所有拓扑达成」;
5. ⛔ **不得**读成「B4 被推翻」—— B4 由**模型级** h3 v2 run 达成(per 台账 Entry #228 ③);本则只是把该形态补到**拓扑级**;
6. ⛔ 本则**不裁决** retention(维持 **2026-11-08 · 十四**(Entry #295)的 retention **丙**)。

### ④ Verification(可勾选 · 前瞻)

- [x] 本则已追加,且本文件正文与**全部**既有 SU **逐字未变**;新增 invariant 数 = **0**
- [x] ① 的 7 项**逐项**可复验(run 目录 + `test/cep_e2e_runs.jsonl` 第 3 条 + 台账 Entry #396)
- [x] ② 的三处载体处置**显式**;指针漂移**已登记为残余**
- [x] ③ 的 6 条口径齐备(尤其第 3 / 5 条)
- [x] 冻结面五步授权已执行:台账 **Entry #397** 先落 → **commit 本则 + `ADR-CEP-19` SU + `ADR-CEP-06` SU + 索引重生成** → `cep_freeze_check.sh --update --authorized-by "Entry #394"` → **清单单独 commit** → 无参复验 provenance 通过

## 附录 · Status Update 2026-11-13(证据档位阶梯 · per 台账 Entry #404)—— 三档阶梯 + 档位声明义务 + 跨档聚合禁令

> **性质**:纯**追加 SU**(append-only)。⛔ 不改本文件正文与任何既有 SU —— **逐字保留不回改**;⛔ 新增 invariant 数 = **0**。
> **依据**:`ADR-CEP-20`(v1.0 · 决策 6)· change `cep-evidence-tier-declaration` · 台账 **Entry #403**(立项)/ **#404**(本则落盘)· **Entry #402**(ADR 签发回执)

### ① 能力阶梯(三档 · 强度**不可跨档比较**)

| 档 | 载体 | 违例类证据强度 | 机器载体 |
|---|---|---|---|
| **0** | 拓扑级 E2E 装置(`StubCacheEndpointTLM` + `CohIfResponderTLM`) | **样本通路活性**(⛔ **非**语义判据) | `scripts/test/cep_full_green_run_check.sh` 的 **C1'** + `observation_keys.memory_ops_checked_addrs` |
| **1** | 模型级 `ConsistencyCompletionModel`(B4 的载体) | **语义判据**(三负控 + 耦合探针 + watchdog 非空洞) | `ADR-CEP-06` SU#4 ② 六条非空洞性约束 |
| **2** | 协议级引擎(`include/tlm_legacy/cep/*_protocol_engine.hh`) | **协议语义**(天花板) | `ADR-CEP-12` 的实例面 ⇒ ⏭ 观测面**未建**(另立 change 评估) |

### ② 两条义务(⛔ 引用一致性结论时不可省)

1. **档位声明义务** —— 任何一致性断言**必须**声明档位与载体;⛔ **禁止跨档比较强度**(档 0 的 0 **不得**与档 1 的 0 并列引用);
2. **跨档聚合禁令** —— ⚠️ **本仓的对账注册表与报告词表不分档**:`test/cep_e2e_runs.jsonl` 里**唯一**的 `"ic3_verdict": "✓ 通过"` 是**档 0**;`ic3_verdict` 的三态词表**不含档位维度** ⇒ ⇒ **按 `hypothesis_id` 聚合 verdict 前必须同读同条目的 `evidence_scope`**,⛔ 不得仅凭 verdict 计数。档位登记的机器面 = `test/cep_e2e_run_tiers.json` + `scripts/test/cep_e2e_reconcile_check.sh`(T1~T3 + T2b)。⚠️ **T2b 的豁免是显式的**:历史 2 条框架 run 早于 `ADR-CEP-20`,其 `evidence_scope` 无档位词 ⇒ 登记于档位表的 `grandfathered`(⛔ 非静默跳过;台账 append-only ⛔ 不可回改)。

### ③ 档 0 的口径(⛔ 随引用重复)

- 本装置**无 sharer 语义** ⇒ **SWMR 违例结构上不可达**(喂料通路只调合法写 `write()`,`write()` 不累加 `swmr`)⇒ ⛔ **不产出 SWMR 检测力见证**;
- 写数据**恒 0** + home 只回显 ⇒ **无版本语义** ⇒ data-value 检查**无判别力**;
- ⇒ 该 0 是「**本装置无该形态**」的 0,⛔ **不得**表述为「已证明协议层无违例」,⛔ **不得**称「检测力已证」;⛔ **一次通过态实例 ≠**「所有协议族 / 所有拓扑达成」;⛔ **不得**读成「B4 被推翻」(B4 由**档 1** 达成)。

### ④ Verification(可勾选 · 前瞻)

- [x] 本则已追加,且本文件正文与**全部**既有 SU **逐字未变**;新增 invariant 数 = **0**
- [x] ① 三档与 ② 两条义务齐备;⛔ 未把档 0 的通过态与档 1 / 档 2 的强度并列
- [x] ③ 的五条口径齐备(尤其「SWMR 结构不可达」「不得称检测力已证」)
- [x] 档位登记的机器面可机判(`test/cep_e2e_run_tiers.json` + T1~T3/T2b + 4 条决定性变异)
- [x] 冻结面五步授权已执行:台账 **Entry #404** 先落 → **commit 本则 + 索引重生成** → `cep_freeze_check.sh --update --authorized-by "Entry #404"` → **清单单独 commit** → 无参复验 provenance 通过

**关联**:`ADR-CEP-20` 决策 6 / §5 抓取点 6 · 台账 **Entry #404** / **#403** / **#402** · `ADR-CEP-06` SU#4 ② · `ADR-CEP-12` · `docs/guide/cep-usage.md` §12.9 · `test/cep_e2e_run_tiers.json`

## Status Update 2026-11-14(档 2 协议级观测面 · per 台账 Entry #410)—— 天花板档的**载体形态**与**读法边界**

> **性质**:纯**追加** SU(append-only)。⛔ 不改本文件正文与任何既有 SU —— **逐字保留不回改**;新增 invariant 数 = **0**。
> **依据**:`ADR-CEP-20`(v1.0 · 决策 5 / 6)· change `cep-evidence-tier2-minimal-slice` · 台账 **Entry #408**(architect 裁决 R1~R8 + 勘误)/ **#409**(草稿 v2)/ **#410**(实施回执)
> ⚠️ 本则**不改**任何已签批 ADR。

### ① 档 2 的载体(现行)

档 2 = **协议级**(per 决策 6 的三档阶梯)。本则登记其**载体形态**:

| 项 | 现行值 |
|---|---|
| 载体 | **协议级观测面 + 契约级断言** —— `include/tlm_legacy/cep/protocol_engine_base.hh` 的 `EventObservation` + `include/tlm_legacy/cep/mesif_protocol_engine.hh` 的两处观测落点 + `test/test_cep_tier2_observation.cc` |
| 载体种类 | `protocol-engine-observation`(**非 run**) ⇒ ⭔ **无 `run_id` / 无 `ic3_verdict` / 无「通过态」** |
| 覆盖范围 | **单族(`mesif`)/ 单拓扑 / 一次实例** |
| 版本口径 | **无版本维** —— per-engine 私有写序在「自读自写」下是恒等式 ⇒ 恒 0 ⇒ 证伪判别力 ⇒ ⛔ **非**协议语义版本 |
| 登记面 | `test/cep_evidence_tiers.json`(**旁挂**;与 `test/cep_e2e_run_tiers.json` **分表** —— 后者只登记 run 级档位)· 闸 `scripts/test/cep_e2e_reconcile_check.sh` 的 **T4 / T5** |

⚠️ **阶梯表档 2 行的现行载体 cell** = 「**协议级观测面 + 契约级断言(⭕ 无 run / 无通过态)**」—— 取代本文件附录 SU「证据档位阶梯」节里档 2 行的「⭕ 观测面未建(另立 change 评估)」;⛔ 既有行**逐字保留**,本则只给**现行值**。

### ② 读法边界(⛔ 随引用重复)

1. ⛔ **档 2 无「通过态」** —— 本档位不产 4 件套 run ⇒ 无 verdict ⇒ **不得**宣称「档 2 已通过」;
2. ⛔ **data-value 维在生产流恒 0** = 「**本装置无该形态**」(本模型无本地缓存数据版本)⇒ ⛔ **不得**称「检测力已证」;其可达形态**仅限**「注入陈旧副本」的负控;
3. ⛔ **档 2 与档 1 正交** —— 档 2 判**协议引擎状态机 + 目录可见性**;档 1 判**完成域模型** ⇒ ⛔ **不得**宣称「档 2 强于档 1」;档位排序语义 = 「**装置归属层级**」(已签批,per 本文件同节引用的阶梯表)⇒ 跨档强度**不可比**;
4. ⛔ **档 2 判别力 ≠ 协议语义全覆盖** —— 权限维与标签维不在本档位范围内;
5. ⛔ **一次实例 ≠ 所有族 / 所有拓扑达成**;
6. ✅ **「不可判」与「零违例」严格区分** —— 装配前提不成立(目录未接线 / 节点未映射到 sharer 位 / 目录层级越界)或观测记录被丢弃 ⇒ 判「**不可判**」⇒ ⛔ 不得记为零违例。

### ③ 判据口径(协议级)

- **SWMR 判定行** = 「状态迁移落点 + 写事件 + 迁移后为脏态」;装行落点**显式豁免**(同一次写产生 2 条迁移记录 + 1 条装行记录 ⇒ 逐行计数会重复计数);
- **违例条件** = 「写时该地址的 sharer 快照中除本节点外仍有其他持有者」⇒ 归因 = **home 侧可见性**(run 内 home 行为);
- **计数**按「写 episode」归并后计 ⇒ ⛔ 不按原始行计。

### ④ Verification(可勾选 · 前瞻)

- [x] 本则已追加,且本文件正文与**全部**既有 SU **逐字未变**;新增 invariant 数 = **0**
- [x] ① 的载体形态 / 覆盖范围 / 版本口径 / 登记面四项齐备
- [x] ② 的六条读法边界齐备
- [x] ③ 的判定口径与 design 的 D-3 一致
- [x] 登记面机器面可机判(`test/cep_evidence_tiers.json` + T4 / T5 + 2 条决定性变异)
- [x] 索引已重生成(`scripts/cep/generate_doc_index.py --write`)

**关联**:`ADR-CEP-20` 决策 5 / 6 · 台账 **Entry #410** / **#409** / **#408** · `openspec/changes/archive/2026-11-14-cep-evidence-tier2-minimal-slice/` · `openspec/specs/cep-evidence-tier2-observation/spec.md` · `include/tlm_legacy/cep/protocol_engine_base.hh` · `include/tlm_legacy/cep/mesif_protocol_engine.hh` · `test/test_cep_tier2_observation.cc` · `test/cep_evidence_tiers.json` · `scripts/test/cep_e2e_reconcile_check.sh` · `docs/guide/cep-usage.md` §12.10

## Status Update 2026-11-14(二 · objective 归档 + 口径 ④ ratify · per 台账 Entry #419)—— 终局 Ⅲ-甲:**归档与 DoD Go 解耦**

> **性质**:纯**追加** SU(append-only)。⛔ 不改本文件正文与任何既有 SU —— **逐字保留不回改**;新增 invariant 数 = **0**;⛔ 未新建 ADR。
> **依据**:台账 **Entry #264**(口径 ② 判定句 · 明文保留「或用户另行裁决 DoD 结构」的改判授权)· **Entry #332**(口径 ④ + MUST-FIX-1~4 + ⑯ BLOCKER 闭合)· **Entry #334 ①**(§8.3 ④ 订正)· **Entry #385 / #386**(MUST-FIX-3 / 4 落地 = 台账 `## §14`)· **Entry #419**(用户 ratify 记录 + 落盘回执)· `.rddf/reviews/cep-b3b2-archive-ruling-2026-11-14.md`(裁决 · oracle 第 1 轮 + critic **第 2 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER**)
> **用户裁决**(2026-11-14 · 逐项签字):**R-1 = A(解耦归档与 DoD Go)** · **R-2 = 是(ratify 口径 ④)** · **R-3 = ⏸ 暂存归档**(确认性)

### ① 归档事件(终局 **Ⅲ-甲**)

| 项 | 值 |
|---|---|
| 归档日期 | **2026-11-14** |
| 终局分支 | **Ⅲ-甲** = 终局 Ⅲ(用户改判)的**首次实例化**(台账 `§14.2` Ⅲ 行的行内追加 + **`§14.8`** 归档事件登记) |
| 归档语义 | **⏸ 暂存归档** —— ⛔ **非** ✅ 已完成归档(`B3b-2` = `0/4` ⏭ ⇒ 能力未落地;per MUST-FIX-3 ② 硬约束) |
| 归档判据 | 台账 `§8.3` **四条**(① 14/14 change archived with sync ② §9 八假设全有结论 ③ §8.2 Kill/Pivot 未触发 ④ 交接文档完成)—— 2026-11-14 **实测全部满足**;④ 的早期误判已由 `Entry #334 ①` 订正 |
| frontmatter | `status: archived` · `last_revised: 2026-11-14` · `review_by` 保留(schema `required`) |

### ② ⚠️ 解耦声明(**本则最重要的一条**)

> **「objective 归档」≠「终态 DoD Go 已开」≠「`B3b-2` 已关闭」。**

- 终态 DoD Go **仍挂起**(`B3b-2` = **`0/4` ⏭** 未动);`§12` 的 Stage Go 表终态行仍 `⏳`;
- **分母未缩**(仍 4)· **DoD 12 条文本未改** · **零 ADR 改动** · **新增 invariant 数 = 0**;
- ⛔ **不得**把本则读作「平台已完成」或「B3b-2 已达成」;
- 归档只是把 objective 送进**维护态**(新协议族走 add-feature + 单 change),⛔ 不改变任何判据。

### ③ 口径 ④ **已 ratify** —— 生效范围严格限定

- **生效的是什么**:`B3b-2` 的**终态登记规则** = 「✅ `N/4`」(N = 有引擎 + L4 E2E 的族数,**N ≥ 1**;M = 4 − N 为授权 ⏭ 族,**逐族机器可查登记 + 逐族触发条件 + 台账锚**)⇒ 将来**任一**受限族经 D-4 ①/② 满足 T1–T4 并交付引擎 + L4 E2E ⇒ 重新普查 ⇒ 改判计数 ⇒ 按上述格式登记,**无需重开裁决**;
- ⛔ **不生效的是什么**:`B3b-2` = **0/4 ⏭ 未达成(维持)** ⇒ **终局 Ⅰ 不触发** ⇒ 终态门**今天仍不开**;「ratify」**不是**「达成」;
- ⚠️ **不可逆**:MUST-FIX-4 的回滚触发条件 ①(「用户不 ratify ⇒ 回落 interim 乙」)**已永久失效** ⇒ 只剩 ②(N=1 登记出错)③(三处重裁被证明不可行)两种**错误型**回滚;
- ⚠️ **回滚载体仍在**(`§14.7` 双载体:本文件新 SU 显式撤销 + 台账 append-only 撤回标记)⇒ 撤回标记登记当前为**空占位**。

### ④ 4 族义务:随义务转移,**机器约束不放松**

| 义务 | 转移后的真源 |
|---|---|
| `B3b-2` 逐族判定 | `test/cep_b3b2_deferrals.json`(4 族 × 6 字段)= **判据真源** |
| `B3b-2` 判定闸 | `scripts/test/cep_b3b2_deferral_check.sh` = **机器执行**(4 族仍被逐族机检) |
| 读者入口 | 本文件 §12(Stage 4+ 维护态交接)= **单向指针** |
| 归档事件索引 | 台账 **`§14.8`** + **`§14.2` Ⅲ 行** |

⇒ ⛔ **本文件不复写判定规则**(单一真源纪律)。

### ⑤ Verification(可勾选 · 前瞻)

- [x] ① 归档事件四项(日期 / 终局 / 语义 / 判据)齐备且与台账 `§14.8` 一致
- [x] ② 解耦声明的四条边界齐备(DoD Go 仍挂起 · 分母未缩 · DoD 文本未改 · 不得读作平台已完成)
- [x] ③ 口径 ④ 的**生效 / 不生效**两面与**不可逆**均已逐字写明
- [x] ④ 4 族义务转移的四个载体齐备,且 `test/cep_b3b2_deferrals.json` **零 diff**
- [x] 索引已重生成(`scripts/cep/generate_doc_index.py --write`),`cep_index_position_check.sh` rc=0

**关联**:台账 **Entry #419**(ratify + 落盘)· **#418**(裁决草案 + 双审)· **#264** / **#332** / **#334** / **#385** / **#386** · `§14.8` · `§14.2` · `.rddf/reviews/cep-b3b2-archive-ruling-2026-11-14.md` · `docs/guide/cep-usage.md` §12.7 / §12.8

## Status Update 2026-11-14(架构文档对齐订正 · 台账 `backlog: cep-architecture-doc-alignment-2026-11-14`)—— 文档 ↔ 代码 10 处漂移的措辞澄清 + 6 处残余登记

> **性质**:纯**追加** SU(append-only)。⛔ 不改本文件既有正文与任何既有 SU —— **逐字保留不回改**;新增 invariant 数 = **0**。
> **依据**:architect 域**只读核对 + 就地措辞订正**(2026-11-14 实测)· 审稿报告 `.rddf/reviews/cep-architecture-doc-alignment-2026-11-14.md`
> ⚠️ **不改任何已签批 ADR** —— 5 份 ADR 引用「16 adapter 实例」(`ADR-CEP-00` / `ADR-CEP-00A` / `ADR-CEP-12` / `ADR-CEP-17` / `ADR-CEP-18`);ADR 不可变(只追加 SU)⇒ **口径以其自身理由句为准**(`ADR-CEP-12` 已写明「16 是下界」)⇒ 本则只澄清**真源 1 文档侧**的读法。

### ① 10 处漂移与处置(4 个文件)

| # | 位置 | 漂移 | 处置 |
|:--:|---|---|---|
| 1 | §1.1 三类问题表「目录层」行 | 写「Sharer Tracker **5** 实现」,与同文件 §1.4 / §8.2 的「**6** 实现」**自相矛盾**;代码真源 `kTrackerTraits` = **6 行** | → 「**6** 实现」 |
| 2 | §5.2 标题 | 同上(「5 实现」) | → 「**6** 实现」 |
| 3 | `docs/architecture/cep/directory-ordering.md` §5.2 表 | 表体只列 **5 行**,**缺 `HierarchicalDirectory` 整行**(caps 四属性与其余 5 行均与代码逐键一致) | 补第 6 行 + 加「枚举名 vs 实现类名」注 |
| 4 | §1.4 gem5 对比表「仓归属」 | 写 `src/tlm/cep/` —— **该目录不存在**(CEP 为 header-only,实体在 `include/tlm_legacy/cep/`) | → `include/tlm_legacy/cep/` |
| 5 | §1.4 gem5 对比表「协议实现数」 | 「16 adapter 实例」可被读成「已实现 16」;实况 **8 实例 / 8 adapter** | 列名 →「协议实例数(declared / implemented)」+ 加「16 = 下界/目标;已实现 8;Ruby 族 0」限定 |
| 6 | §2.1 分层图 Protocol Engine 注 | 插件族清单暗示 5 族皆有插件;实况 **CXL 2.0 / CXL 3.0 对称 / NVLink 无引擎** | 加限定(引擎 5 个 + 无引擎 3 族) |
| 7 | `docs/architecture/cep/protocol-engine.md` §5.1 引言 | 「当前口径 = 16 个 adapter 实例」**无「下界」限定** | 加「下界 / 目标口径」+ 已实现 8 实例 / 8 adapter |
| 8 | 同上 §5.1.1 | 「6 族」与声明侧 `family` 字段(`industrial` 7 + `academic` 1)不一致且未说明 | 加族标签口径 + 实现计数口径 + 「adapter 列有值 ≠ 有引擎」 |
| 9 | 同上 §5.1.2 | 「判定」列「✅ 直接支持」可被读成「已支持」;实况 **Ruby 族 8 实例落地 0** | 加「判定 = 可行性判定」+ 落地 0 + 「本族无实现队列位」 |
| 10 | `docs/architecture/cep/simulation-and-experiment.md` §7.2 | 写 `_not_collected_reason`;**schema 真源字段 = `_not_collected`**(per-metric 原因表) | → `_not_collected`(+ 原因表说明) |
| **11(残余登记)** | `docs/architecture/06-inter-module-network.md`(真源 1,活体)+ `docs/research/cep-coherence-protocol-space-survey.md`(活体调研)+ **冻结面**:`docs/architecture/06-bis-coherence-as-network-extension.md` 与 `ADR-CEP-00` / `ADR-CEP-16` / `ADR-CEP-17` | 同型「Sharer Tracker **5** 实现」残留 | **本批不改** —— 活体 2 处登记为 `backlog: cep-sharer-tracker-5-residual-2026-11-14`;冻结面 4 处按 **ADR / superseded 正文不可变**纪律**仅登记不追改** ⇒ 故本则标题的「10 处」指**本批已处置 10 处**,不含本行的 6 处残余 |

### ② 读法边界(⛔ 随引用重复)

1. ⛔ **「16 个 adapter 实例」不得读作「已实现 16 个」** —— 它是 **declared / 目标口径**(§5.1.1 的 8 + §5.1.2 的 8);**已实现 = 8 实例 / 8 adapter**(唯一依据 = `include/tlm_legacy/cep/protocol_instances.json` 的 `status=implemented`)。
2. ⛔ **Ruby-SLICC 族 8 实例落地 0** —— 「✅ 直接支持」= **可行性判定**(可映射到既有 tracker 能力),**不是「已支持」**;该族**无实现队列位**(§4.0 的 14 个 change 无 Ruby 行)。
3. ⛔ **「6 族」是来源族叙述口径** —— 声明侧 `family` 字段实为 `industrial` **7** + `academic` **1**(`tilelink_c`)⇒ **族标签以声明源为准**。
4. ⛔ **Sharer Tracker = 6 实现**(非 5)—— 代码真源 = `include/tlm_legacy/cep/sharer_tracker.hh` 的 `kTrackerTraits` 6 行。
5. ⛔ **两层仍无 CEP 自有运行时载体** —— Core·TrafficGen(通用 `TrafficGenTLM`,非 CEP 载体)与 Fabric&Transport Plane(仅 `fabric.json` 声明 + 装配期闸)⇒ 本则**不宣称**这两层已落地(per 本文件既有 SU 的「实施前不得宣称已落地」)。

### ③ Verification(可勾选 · 前瞻)

- [x] 本则已**追加**,本文件既有正文与**全部**既有 SU **逐字未变**;新增 invariant 数 = **0**
- [x] ① 的 **10 处已处置 + 1 行残余登记**逐处可追(文件 + 位置 + 漂移 + 处置);**零代码 / 零 spec / 零 ADR 改动**
- [x] ② 的 5 条读法边界齐备
- [x] **跨仓机器锚点未破**:`docs/architecture/cep/protocol-engine.md:16` 的锚点字面量「16 个 adapter 实例」**逐字保留**;`07 号` 的活锚点(实测 ≤ 690)与 `path:line` 锚点(`:639` / `:696` / `:582-600`)**零位移**(本则插在索引之前 ⇒ 索引之前行号不变)
- [x] **测试锁未破**:`test/test_cep_schema.cc` 的 5 处字面量锁(「16 个 adapter 实例」/「不重复计 adapter」/「5 个一致性模型语义索引」/「6 族 / 8 实例」/「1 族 / 8 实例」)与 §5.1.1 / §5.1.2 的行数锁(**8 / 8**)**全部保留** ⇒ **零测试改动**
- [x] 索引已重生成(`scripts/cep/generate_doc_index.py --write`),`cep_index_position_check.sh` rc=0

**关联**:`.rddf/reviews/cep-architecture-doc-alignment-2026-11-14.md`(审稿报告)· `docs/architecture/cep/protocol-engine.md` · `docs/architecture/cep/directory-ordering.md` · `docs/architecture/cep/simulation-and-experiment.md` · `include/tlm_legacy/cep/protocol_instances.json` · `include/tlm_legacy/cep/sharer_tracker.hh` · `ADR-CEP-12`(「16 = 下界」理由句)· 台账 `backlog: cep-architecture-doc-alignment-2026-11-14` · 台账 `backlog: cep-sharer-tracker-5-residual-2026-11-14`(① 表第 11 行的活体残余)

> ⚠️ **冻结面授权链的时序(⛔ 随引用重复)**:本则改动的 4 个文件**全在 M1 冻结面**(86 产物,per `docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json`)⇒ `cep_freeze_check.sh` 报红是**预期态**;`--update` 的 `--authorized-by <台账 entry id>` 为**必填**,而台账唯一写入方是 **rdd-planner** ⇒ **须待 planner 落台账 Entry 后**方可执行 `--update` ⇒ 在此之前本则的**冻结清单 provenance 未闭合**。索引 B 的「台账」列暂显 `—`(generator 只识别 `台账 Entry #N`;`—` 有先例)⇒ **本则的台账可追性由上行的 `backlog:` 指针承担**。

## Status Update 2026-11-21(档 2 第二族 `tilelink_c` · tracker 侧载体 · per 台账 Entry #516)—— 档 2 的**载体形态**由一族扩为两族

> **性质**:纯**追加** SU(append-only)。⛔ 不改本文件既有正文与任何既有 SU —— **逐字保留不重写**。
> **依据**:`.rddf/improvements/cep-tilelink-home-side-state-driver.md`(登记册 §6.4 队列 2 的 **I-7b**)· 实施形态裁决 `.rddf/reviews/cep-i7b-adjudication-2026-11-21.md`(Q-1 逐行 basis 纪律 + Q-2 契约面主体;oracle APPROVE / critic APPROVE_WITH_CONDITIONS,2 条条件 BLOCKER 复审已闭合)· 用户 ratify(2026-11-21)。

### ① 档 2 的载体形态:从「一族一形态」到「两族两形态」

| # | 族 | 载体形态(`carrier_kind`) | 产生点 | 观测粒度 |
|:--:|---|---|---|---|
| 1 | `mesif` | `protocol-engine-observation` | 协议级引擎的**状态迁移 / 行数据装入**落点 | per-event |
| 2 | `tilelink_c` | `tracker-observation` | home 侧**消息簿记层**的**驱动边界** | per-installation |

- 族 2 的载体 = `include/tlm_legacy/cep/tilelink_home_state_driver.hh`(header-only · **被动**簿记层:把输入消息流翻译为树表安装,⛔ 不自主发 `Probe`/`Grant`,不做超时与 transient 处理)。
- 观测取 `TreeManager::view_of` 的 const 纯查询(I-7a 提供),快照时点 = **安装前**;观测点⛔ 不在 `TreeManager` 内部(观测自己维持的不变量 = 同义反复 ⇒ 必绿)。
- 两族登记面 = `test/cep_evidence_tiers.json` 的 `evidence_tiers`(2 条);跨表闭合与载体词表由 `scripts/test/cep_e2e_reconcile_check.sh` 的 **T8**(两表双向一致)/ **T9**(载体词表封闭 + 两位互异)机检。

### ② 读法(⛔ 随引用重复)

1. **两族 / 两种载体形态** —— ⛔ 不等于各族均已达成本档位;`coverage_map` 中 `tier2_applicable = false` 的族(如 `moesi_gpu` 的 CONSERVATIVE、`nvlink_4` 的全广播)仍**判据无判别力**。
2. **单子树** —— 族 2 的覆盖范围限**本子树内**:`TreeManager` 的 `Scope::SUBTREE` + `ESCALATE_UP` ⇒ 兄弟/祖先子树的持有者在本 tracker 上恒不可见。
3. **单 tracker 实例** —— 族 2 的 `instances = 1`、`topologies = ["single-topology"]`;⛔ 一次实例不构成跨拓扑 / 多实例的证据。
4. **无通过态** —— 档 2 不产 4 件套 run ⇒ 无 `hypothesis_id` / 无 verdict;⛔ 「观测到 0 违例」不得读作本档位的通过态。
5. **不可判 ≠ 零违例** —— 装配前提不成立(node 未映射 / 多 Tip)、载荷超域、观测面关闭、丢弃计数非零 ⇒ 一律计**不可判**(⛔ 不得记 0)。
6. **族 2 不覆盖 data-value 维** —— `Trunk` 折叠为 `Branch` ⇒ may-contain-dirty 在 `dirty`(= Tip 集)掩码上不可见;观测记录内⛔ 无引擎态的迁移前后态 / 数据前后值。

### ③ Verification(可勾选 · 前瞻)

- [x] 本则已**追加**;本文件既有正文与**全部**既有 SU **逐字未变**(索引段按生成器重生成 ⇒ 行号随之更新,非内容改写);新增 invariant 数 = **0**
- [x] 档 2 登记面 **2 条**(`mesif-observation` + `tilelink_c-observation`),`carrier_kind` 互异且落在封闭词表内(T9)
- [x] 两条目的 `family` 均在 `coverage_map.families` 内且该族 `tier2_applicable is True`;反向:每个 `tier2_applicable is True` 的族都有条目覆盖(T8)
- [x] 两条目均 `run_produced = false` / `has_verdict = false`(档 2 ⭔ 不产 run)
- [x] `coverage_map.families.tilelink_c.reason` 追加「**本子树内**」限定(既有文字逐字保留)
- [x] 本段已登记进 `cep_e2e_reconcile_check.sh` 的 `DOC_UNITS` ⇒ T6 的防夸大扫描面覆盖它

**关联**:`openspec/changes/cpptlm-cep-tilelink-home-state-driver/`(本单元 change)· `test/test_cep_tilelink_home_driver.cc`(判定级载体)· `.rddf/reviews/cep-i7b-preflight-2026-11-21.md`(技术探测)· I-7a:`commit a2a4c7ae`(`TreeManager::view_of`)

## §末 文档索引(2026-11-08 移置文末,per 台账 Entry #295)

> **用途**:本文件已 **36 个一级节 / 23 则 Status Update** —— **全部** `## ` 级标题与**全部** Status Update 逐条列于下表(索引 A / 索引 B 由 `scripts/cep/generate_doc_index.py` **全量机械生成**,含**实测行号列**)⇒ 故设本索引(以**零影响**既有 `path:line` 锚点 —— ArchForge 对齐清单按行号锚定)

> ⚠️ **新纪律(per 台账 Entry #295,逐字)**:本索引**永久置于文末**;此后**新增段落 SHALL 插在本索引之前** ⇒ **新增内容永不使既有 `path:line` 锚点位移**;⚠️ **最新 SU 在本索引之前**(⛔ 勿在本文末找最新段)。

> ⚠️ **本索引由脚本生成(零手抄)⇒ 每次追加后重生成**;生成器 = `scripts/cep/generate_doc_index.py`(2026-11-12 落仓,per 台账 Entry #342)⇒ `--write` 就地重写 / `--check` 判漂移。

> ⚠️ **2026-11-12 起**:索引 A / 索引 B **全量列出**(⛔ 不再有「另有 N 个未列入」的 `## ` 标题);自述数 == 索引行数 == 文件**实际** `## ` / SU 数(`cep_index_position_check.sh` 三合一判据 + 行号逐行判据)。⚠️ **待人工判断的导航标注不在索引 A / B**(索引 A/B 是机械视图)⇒ 见索引 C 与 `§11` / `§12` 的正文说明。

### 索引 A · 一级节(36)

| # | 章节 | 行 |
|---|---|---|
| 1 | 1. 文档定位与真源关系 | 43 |
| 2 | 2. 6 层 CEP 架构 | 124 |
| 3 | 3. canonical 10 条 Coherence Interface 流 | 181 |
| 4 | 4. 67 编号位 / 66 条守门 invariant 总表(单一真源) | 192 |
| 5 | 5. Bundle 与协议适配 | 254 |
| 6 | 6. 仿真语义与集成 seam | 277 |
| 7 | 7. 实验输出协议 | 292 |
| 8 | 8. 演进路线与阶段边界 | 307 |
| 9 | 9. Primary ADRs | 400 |
| 10 | 10. References | 428 |
| 11 | 11. Gap → 实现状态映射 | 449 |
| 12 | §附录 · Status Update 2026-10-28(第八则 · per 台账 Entry #88 —— JSON 装配连通性落地 + `INV-CEP-07-IC4` 闭合 + egress 通道语义登记) | 456 |
| 13 | 附录 · Status Update 2026-10-29(第十二则 · per 台账 Entry #96 —— 队列 #9 的 R-1 裁决落地) | 461 |
| 14 | 附录 · Status Update 2026-10-30(第十六则 · per 台账 Entry #106 —— **S1-3 触发后的真实义务**结论) | 466 |
| 15 | Status Update(2026-11-01,per 台账 Entry #131)—— §5.1.1 **CXL 行**的措辞对齐(裁决 ③⑦)+ `cxl_2_0` 实例登记 | 473 |
| 16 | Status Update(2026-11-02,per 台账 Entry #154)—— §5.1.1 / §5.4 / §11 的 **5 处口径订正** + **对称模式的 adapter 形态裁决** | 480 |
| 17 | Status Update 2026-11-04 —— Stage 3 收口的 **5 项架构级裁决**(B3 口径拆分 · 3 项声明假设处置 · `FullMapDirectory` 触发条件 · 跨仓锚点治理不变量 · MOESI-GPU 形态登记) | 487 |
| 18 | Status Update 2026-11-04(#2)—— 实验输出契约的**可执行化**(C1)+ ADR 一决策一文档化的**残留登记与触发条件**(C2) | 496 |
| 19 | Status Update(2026-11-06,per 台账 Entry #238)—— 「转移表真源」的**判定式(T1–T4)** + **TileLink-C 阻塞解除** + 逐族重判 | 506 |
| 20 | Status Update(2026-11-06 · 四,per 台账 Entry #249)—— 「转移表真源」的**来源效力**与 **B3b 计入口径** | 513 |
| 21 | Status Update(2026-11-06 · 五,per 台账 Entry #257)—— D-1「来源效力」的**机器可判落地回填**(命题范围收窄 + 载体覆盖账 + D-4 ③/④ 回填) | 523 |
| 22 | Status Update(2026-11-07 · 八,per 台账 Entry #282)—— **G1~G3 的 4 条待裁决点裁定**(architect)+ G1 形态修正为「组合式 wrapper」 | 529 |
| 23 | Status Update(2026-11-08 · 十一,per 台账 Entry #288)—— **「Core·TrafficGen 主干」的架构决策登记**(10 条统一)+ 实施前**不得宣称已落地** | 534 |
| 24 | Status Update(2026-11-08 · 十二,per 台账 Entry #292)—— **4 项决策面勘误与补充**(D-0 定位改写 / `:71` 撤销理由 / 状态追认 / 拓扑分档判据 **J-9**) | 543 |
| 25 | Status Update(2026-11-08 · 十三,per 台账 Entry #293)—— **声明面落点裁定回填**(= **甲**)+ **D-9 元数据字段增补**(F-12) | 551 |
| 26 | Status Update(2026-11-08 · 十四,per 台账 Entry #295)—— **F-08 残余裁定**(索引**移到文末** + 新纪律 + 具名闸)+ **retention 裁定 = 丙**(指针) | 556 |
| 27 | 12. CEP 使用手册(Stage 4+ 维护态交接) | 561 |
| 28 | Status Update 2026-11-12(per 台账 Entry #363)—— **R-c 机器检查已落地**(D0 堵法 ② 兑现)+ 收口指针改指新闸 | 571 |
| 29 | Status Update 2026-11-13(per 台账 Entry #373)—— **DoD 读法口径订正**(MUST-FIX-1 = Stage 4+ 准入按事件 · MUST-FIX-2 = 禁令作用域重裁) | 602 |
| 30 | 附录 · Status Update 2026-11-13(拓扑级 IC3 通过态 · per 台账 Entry #396 + #397)—— 拓扑级「全绿 run」的**证据面登记** | 639 |
| 31 | 附录 · Status Update 2026-11-13(证据档位阶梯 · per 台账 Entry #404)—— 三档阶梯 + 档位声明义务 + 跨档聚合禁令 | 685 |
| 32 | Status Update 2026-11-14(档 2 协议级观测面 · per 台账 Entry #410)—— 天花板档的**载体形态**与**读法边界** | 719 |
| 33 | Status Update 2026-11-14(二 · objective 归档 + 口径 ④ ratify · per 台账 Entry #419)—— 终局 Ⅲ-甲:**归档与 DoD Go 解耦** | 765 |
| 34 | Status Update 2026-11-14(架构文档对齐订正 · 台账 `backlog: cep-architecture-doc-alignment-2026-11-14`)—— 文档 ↔ 代码 10 处漂移的措辞澄清 + 6 处残余登记 | 818 |
| 35 | Status Update 2026-11-21(档 2 第二族 `tilelink_c` · tracker 侧载体 · per 台账 Entry #516)—— 档 2 的**载体形态**由一族扩为两族 | 861 |
| 36 | §末 文档索引(2026-11-08 移置文末,per 台账 Entry #295) | 897 |

### 索引 B · Status Update(23 · 2026-10-28 起)

| # | 日期 | 主题 | 台账 | 行 |
|---|---|---|---|---|
| 1 | 2026-10-28 | §附录 · Status Update 2026-10-28(第八则 · per 台账 Entry #88 —— JSON 装配连通性落地 + `INV-CEP-07-IC4` 闭合 + egress 通道语义登记) | Entry #88 | 456 |
| 2 | 2026-10-29 | 附录 · Status Update 2026-10-29(第十二则 · per 台账 Entry #96 —— 队列 #9 的 R-1 裁决落地) | Entry #96 | 461 |
| 3 | 2026-10-30 | 附录 · Status Update 2026-10-30(第十六则 · per 台账 Entry #106 —— **S1-3 触发后的真实义务**结论) | Entry #106 | 466 |
| 4 | 2026-11-01 | Status Update(2026-11-01,per 台账 Entry #131)—— §5.1.1 **CXL 行**的措辞对齐(裁决 ③⑦)+ `cxl_2_0` 实例登记 | Entry #131 | 473 |
| 5 | 2026-11-02 | Status Update(2026-11-02,per 台账 Entry #154)—— §5.1.1 / §5.4 / §11 的 **5 处口径订正** + **对称模式的 adapter 形态裁决** | Entry #154 | 480 |
| 6 | 2026-11-04 | Status Update 2026-11-04 —— Stage 3 收口的 **5 项架构级裁决**(B3 口径拆分 · 3 项声明假设处置 · `FullMapDirectory` 触发条件 · 跨仓锚点治理不变量 · MOESI-GPU 形态登记) | — | 487 |
| 7 | 2026-11-04 | Status Update 2026-11-04(#2)—— 实验输出契约的**可执行化**(C1)+ ADR 一决策一文档化的**残留登记与触发条件**(C2) | — | 496 |
| 8 | 2026-11-06 | Status Update(2026-11-06,per 台账 Entry #238)—— 「转移表真源」的**判定式(T1–T4)** + **TileLink-C 阻塞解除** + 逐族重判 | Entry #238 | 506 |
| 9 | 2026-11-06 | Status Update(2026-11-06 · 四,per 台账 Entry #249)—— 「转移表真源」的**来源效力**与 **B3b 计入口径** | Entry #249 | 513 |
| 10 | 2026-11-06 | Status Update(2026-11-06 · 五,per 台账 Entry #257)—— D-1「来源效力」的**机器可判落地回填**(命题范围收窄 + 载体覆盖账 + D-4 ③/④ 回填) | Entry #257 | 523 |
| 11 | 2026-11-07 | Status Update(2026-11-07 · 八,per 台账 Entry #282)—— **G1~G3 的 4 条待裁决点裁定**(architect)+ G1 形态修正为「组合式 wrapper」 | Entry #282 | 529 |
| 12 | 2026-11-08 | Status Update(2026-11-08 · 十一,per 台账 Entry #288)—— **「Core·TrafficGen 主干」的架构决策登记**(10 条统一)+ 实施前**不得宣称已落地** | Entry #288 | 534 |
| 13 | 2026-11-08 | Status Update(2026-11-08 · 十二,per 台账 Entry #292)—— **4 项决策面勘误与补充**(D-0 定位改写 / `:71` 撤销理由 / 状态追认 / 拓扑分档判据 **J-9**) | Entry #292 | 543 |
| 14 | 2026-11-08 | Status Update(2026-11-08 · 十三,per 台账 Entry #293)—— **声明面落点裁定回填**(= **甲**)+ **D-9 元数据字段增补**(F-12) | Entry #293 | 551 |
| 15 | 2026-11-08 | Status Update(2026-11-08 · 十四,per 台账 Entry #295)—— **F-08 残余裁定**(索引**移到文末** + 新纪律 + 具名闸)+ **retention 裁定 = 丙**(指针) | Entry #295 | 556 |
| 16 | 2026-11-12 | Status Update 2026-11-12(per 台账 Entry #363)—— **R-c 机器检查已落地**(D0 堵法 ② 兑现)+ 收口指针改指新闸 | Entry #363 | 571 |
| 17 | 2026-11-13 | Status Update 2026-11-13(per 台账 Entry #373)—— **DoD 读法口径订正**(MUST-FIX-1 = Stage 4+ 准入按事件 · MUST-FIX-2 = 禁令作用域重裁) | Entry #373 | 602 |
| 18 | 2026-11-13 | 附录 · Status Update 2026-11-13(拓扑级 IC3 通过态 · per 台账 Entry #396 + #397)—— 拓扑级「全绿 run」的**证据面登记** | Entry #396 | 639 |
| 19 | 2026-11-13 | 附录 · Status Update 2026-11-13(证据档位阶梯 · per 台账 Entry #404)—— 三档阶梯 + 档位声明义务 + 跨档聚合禁令 | Entry #404 | 685 |
| 20 | 2026-11-14 | Status Update 2026-11-14(档 2 协议级观测面 · per 台账 Entry #410)—— 天花板档的**载体形态**与**读法边界** | Entry #410 | 719 |
| 21 | 2026-11-14 | Status Update 2026-11-14(二 · objective 归档 + 口径 ④ ratify · per 台账 Entry #419)—— 终局 Ⅲ-甲:**归档与 DoD Go 解耦** | Entry #419 | 765 |
| 22 | 2026-11-14 | Status Update 2026-11-14(架构文档对齐订正 · 台账 `backlog: cep-architecture-doc-alignment-2026-11-14`)—— 文档 ↔ 代码 10 处漂移的措辞澄清 + 6 处残余登记 | — | 818 |
| 23 | 2026-11-21 | Status Update 2026-11-21(档 2 第二族 `tilelink_c` · tracker 侧载体 · per 台账 Entry #516)—— 档 2 的**载体形态**由一族扩为两族 | Entry #516 | 861 |

### 索引 C · 关键表指针(高频查阅)

| 表 | 位置 | 用途 |
|---|---|---|
| §5.1.1 工业硬件协议族 | [`cep/protocol-engine.md`](cep/protocol-engine.md) §5.1.1 | 8 实例 / 6 族(**状态列已迁出** → `obj §4.0-a`) |
| §3.1 canonical 10 流 | [`cep/coherence-interface.md`](cep/coherence-interface.md) §3.1 | 一致性流的唯一清单 |
| §6.4 Null 实现 | [`cep/simulation-and-experiment.md`](cep/simulation-and-experiment.md) §6.4 | 解耦测试兜底 |
| ~~§11 落地状态表~~ | **已迁出** | → `objective-cep-platform §4.0` / `§4.0-a` |
| ~~§12 CEP 使用手册~~ | **已迁出** | → [`docs/guide/cep-usage.md`](../guide/cep-usage.md) |
| §5.1.5 「转移表真源」判定式(T1–T4) | [`cep/protocol-engine.md`](cep/protocol-engine.md) §5.1.5 | **补运行时引擎的触发条件**的唯一判据(四要件合取) |
| §6.3.1 「经网络」定义 + J-9 拓扑分档 | [`cep/fabric-transport.md`](cep/fabric-transport.md) §6.3.1 | 拓扑 A/B 的**可机判判据**;⛔ 防「事务穿过桥」假绿 |
| §7.2.2 「全绿」两级判定 | [`cep/simulation-and-experiment.md`](cep/simulation-and-experiment.md) §7.2.2 | run-validity / hypothesis-verdict 分离 |
| §8.5 文档层治理不变量 | 行 386 | 跨仓锚点两类处置 + **ADR 编辑禁令** + 决策块计数口径的**镜像指针**(规范载体 = `ADR-CEP-00` SU §⑤) |
| **子文档:第 1 层** | [`cep/stub-cache-core.md`](cep/stub-cache-core.md) | §3.2 / §3.3 实体 |
| **子文档:第 2 层** | [`cep/coherence-interface.md`](cep/coherence-interface.md) | §3.1 / §5.4 实体 |
| **子文档:第 3 层** | [`cep/protocol-engine.md`](cep/protocol-engine.md) | §5.1(含 5.1.1~5.1.5)实体 |
| **子文档:第 4 层** | [`cep/directory-ordering.md`](cep/directory-ordering.md) | §5.2 实体 |
| **子文档:第 5 层** | [`cep/collective-plane.md`](cep/collective-plane.md) | §5.3 实体 |
| **子文档:第 6 层(传输层)** | [`cep/fabric-transport.md`](cep/fabric-transport.md) | §6.3 / §6.3.1 实体 |
| **子文档:仿真与实验** | [`cep/simulation-and-experiment.md`](cep/simulation-and-experiment.md) | §6.1/6.2/6.4 + §7 实体 |
| **子文档:Core/TrafficGen** | [`cep/core-traffic-gen.md`](cep/core-traffic-gen.md) | 本层实体 + **决策载体三分**(ASM-1/3/4/7/8/9 + 既有 SU 的 5 条 + §6.3.1);per 批 4 = **已落 ADR**(⛔ 非骨架) |
| **子文档:对拍基准** | [`cep/parity-baseline.md`](cep/parity-baseline.md) | **H7 对拍基准规格**(独立**验证手段**面;上游 = `obj §8.1 R7` / `§9.1 H7` / `§9.2 M3`;⛔ **不在 `§N` 体系内**) |
| `obj-cep-platform.md` §6.2 | 台账 | 终局 DoD 12 条 |

---

**版本**: v0.2 治理收口(2026-11-11,per 台账 Entry #339)—— **总纲 + 9 篇 CEP 子文档**(`docs/architecture/cep/`);v0.1 起草(2026-10-20)+ 17 则 Status Update(2026-10-25 ~ 2026-11-08)**已全部收敛为归宿指针**(per 批 1 瘦身 / 批 2 E 类提炼 / 批 3 按层拆分 / 批 4 A 类落 ADR / 批 5 SU 收口)。
**批准状态**: 🟡 待 Oracle 复审
**维护者**: CppTLM build agent(architect mode)
