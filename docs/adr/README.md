# ADR — 架构决策记录（真源 3）

> **定位**: 真源 3 · 不可变决策。**签发后不改正文**，状态变化只追加 `## Status Update` 段。
> **本索引的「议题 / 状态 / 份数」三列**：由**一次性机械抽取**产生（2026-11-19，抽取契约见 [§7](#7-抽取契约判据面)），**零手抄**。
> **生成器**：`scripts/docs/gen_adr_index.py` —— `--write` 就地重写生成区间，`--check` 判漂移（rc=1）。区间外内容受「外来内容护栏」保护（⛔ 误置正文会被拒绝写盘）。
> **闸**：`scripts/test/docs_adr_index_check.sh`（逐系列计数 / 逐份状态 / 生成器 `--check` 三合一）。
> **快速上手**：只想抓「决策方向」、不想读占 44% 的 `## Status Update` ⇒ 见 [CEP-DECISION-DIGEST.md](./CEP-DECISION-DIGEST.md)（导航面 · ⛔ 非真源 · 冲突以 ADR 正文为准）。

---

<!-- BEGIN ADR INDEX (generated) -->

## 1. 全量统计

| 分组 | 份数 | 状态分布 |
|------|------|---------|
| **CEP 系列**（Coherence Exploration Platform） | 27 | ✅ 已签发 23 · 🟢 Proposed 1 · 🟡 起草中 3 |
| **DGPU 系列**（dGPU 应用架构） | 15 | ✅ 已签发 2 · 🟢 Proposed 1 · 🟡 起草中 2 · 📋 提案 10 |
| **X 系列**（框架基础：事务 / 错误 / 复位 / 参数 / 端口） | 26 | ✅ 已实施 8 · ✅ 已确认 2 · ✅ Accepted 11 · 🟢 Proposed 1 · 🟡 部分实施 1 · 📋 提案 1 · 📋 待确认 1 · 🟡 汇总（多阶段） 1 |
| **其他**（INC / LIB / METRIC / NV / TEMPLATE） | 6 | ✅ 已实施 3 · ✅ 已确认 3 |
| **合计** | **74** | — |

> **口径说明**：`ADR-CEP-NUMBER-MAP.md` 是**编号预分配表**（非决策），计入 CEP 份数；
> `ADR-P1-TEMPLATE.md` 是**模板**（非决策），计入其他份数。
> 本表由 `scripts/docs/gen_adr_index.py` **机械生成**（判据面 = 本文件 §7）；`AGENTS.md` 的「23 份 ADR（= 24 个 `ADR-CEP-*` 文件 − `NUMBER-MAP`）」是**不同口径**，两者均正确。

---

## 2. CEP 系列（Coherence Exploration Platform）

> 治理宪章 = [`ADR-CEP-00-platform-charter-and-governance.md`](./ADR-CEP-00-platform-charter-and-governance.md)；
> **真源章节锚点表** = [`ADR-CEP-00A-real-source-anchor-map.md`](./ADR-CEP-00A-real-source-anchor-map.md)
> （**引用任何 CEP 章节前必查该表**，禁凭记忆写节号）。

| ADR | 议题 | 状态 |
|-----|------|------|
| [ADR-CEP-00-platform-charter-and-governance.md](./ADR-CEP-00-platform-charter-and-governance.md) | Coherence Exploration Platform 跨仓治理与归口 | 🟡 起草中 |
| [ADR-CEP-00A-real-source-anchor-map.md](./ADR-CEP-00A-real-source-anchor-map.md) | Coherence Exploration Platform 真源章节映射表 | 🟡 起草中 |
| [ADR-CEP-01-fabric-collective-plane.md](./ADR-CEP-01-fabric-collective-plane.md) | Fabric Collective Plane 作为旁路平面 | ✅ 已签发 |
| [ADR-CEP-02-coherence-barrier-semantics-clarification.md](./ADR-CEP-02-coherence-barrier-semantics-clarification.md) | Coherence Interface 10 条抽象事务流清单 + barrier 流语义澄清 | ✅ 已签发 |
| [ADR-CEP-03-fabric-collective-plane-internals.md](./ADR-CEP-03-fabric-collective-plane-internals.md) | Fabric Collective Plane 内部接口与跨平面契约 | ✅ 已签发 |
| [ADR-CEP-04-sharer-tracker-abstraction-redesign.md](./ADR-CEP-04-sharer-tracker-abstraction-redesign.md) | Sharer Tracker 抽象重构(D-5 重构 + caps descriptor) | ✅ 已签发 |
| [ADR-CEP-05-stub-cache-core-interface.md](./ADR-CEP-05-stub-cache-core-interface.md) | Stub Cache Core 接口(RN 侧投影 + 折叠映射表) | ✅ 已签发 |
| [ADR-CEP-06-experiment-protocol.md](./ADR-CEP-06-experiment-protocol.md) | Coherence Exploration Platform 实验输出协议 | ✅ 已签发 |
| [ADR-CEP-07-simulation-and-integration-semantics.md](./ADR-CEP-07-simulation-and-integration-semantics.md) | Coherence Exploration Platform 仿真语义与集成 Seam | ✅ 已签发 |
| [ADR-CEP-07A-06bis-artifact-disposition.md](./ADR-CEP-07A-06bis-artifact-disposition.md) | 06-bis 既有产物处置 | ✅ 已签发 |
| [ADR-CEP-08-ordering-point-portability.md](./ADR-CEP-08-ordering-point-portability.md) | Ordering Point 可迁移性规则 | ✅ 已签发 |
| [ADR-CEP-09-multi-vc-arbitration-and-deadlock-freedom.md](./ADR-CEP-09-multi-vc-arbitration-and-deadlock-freedom.md) | 多 VC 路由器仲裁与 VC 分配的死锁自由性论证 | ✅ 已签发 |
| [ADR-CEP-11-protocol-version-locking.md](./ADR-CEP-11-protocol-version-locking.md) | 协议版本锁定与演进策略 | ✅ 已签发 |
| [ADR-CEP-12-protocol-engine-capability-map.md](./ADR-CEP-12-protocol-engine-capability-map.md) | ProtocolEngine 插件能力映射表 Schema | ✅ 已签发 |
| [ADR-CEP-13-coherence-domain-ownership.md](./ADR-CEP-13-coherence-domain-ownership.md) | 一致性域归属与跨域组合判据 | ✅ 已签发 |
| [ADR-CEP-14-stub-contract-tests.md](./ADR-CEP-14-stub-contract-tests.md) | Stub 可验证性合同测试 | ✅ 已签发 |
| [ADR-CEP-15-cachetlm-alignment.md](./ADR-CEP-15-cachetlm-alignment.md) | CppTLM CacheTLM 与 CEP Stub Cache 的对齐边界 | ✅ 已签发 |
| [ADR-CEP-16-06-evolution-route-mapping.md](./ADR-CEP-16-06-evolution-route-mapping.md) | 06 §15.4 Coherence 演进路线 → CEP Stage 映射 | ✅ 已签发 |
| [ADR-CEP-17-ruby-slicc-protocol-family.md](./ADR-CEP-17-ruby-slicc-protocol-family.md) | Ruby-SLICC 协议族接入与协议族抽象语义 | ✅ 已签发 |
| [ADR-CEP-18-protocol-generation-scope.md](./ADR-CEP-18-protocol-generation-scope.md) | 协议生成路线范围(SSP 描述 → 插件生成 vs 纯手写插件) | ✅ 已签发 |
| [ADR-CEP-19-cohif-carrier-and-protocol-bridge.md](./ADR-CEP-19-cohif-carrier-and-protocol-bridge.md) | CohIf 载体(业务 Bundle + ChStream 端口面 + ProtocolBridge 特化) | ✅ 已签发 |
| [ADR-CEP-20-topology-ic3-evidence-strength.md](./ADR-CEP-20-topology-ic3-evidence-strength.md) | 拓扑级 IC3 证据的强度边界与能力阶梯 | ✅ 已签发 |
| [ADR-CEP-21-sharer-bitmap-expansion.md](./ADR-CEP-21-sharer-bitmap-expansion.md) | Sharer 位宽 —— responder bit 映射的**扩容机制**与触发判据 | 🟢 Proposed |
| [ADR-CEP-22-memory-model-source-and-cross-domain-edges.md](./ADR-CEP-22-memory-model-source-and-cross-domain-edges.md) | 每域模型来源与域间边构造规则（操作级复合一致性判据的可判定前置） | ✅ 已签发 |
| [ADR-CEP-23-incomplete-directory-knowledge-boundary.md](./ADR-CEP-23-incomplete-directory-knowledge-boundary.md) | 不完整目录知识的表达边界（Completeness 取值域） | ✅ 已签发 |
| [ADR-CEP-24-user-defined-ssp-declaration.md](./ADR-CEP-24-user-defined-ssp-declaration.md) | 用户自定义稳定态协议（SSP）声明面与自定义接入路径 | ✅ 已签发 |
| [ADR-CEP-NUMBER-MAP.md](./ADR-CEP-NUMBER-MAP.md) | Coherence Exploration Platform 编号预分配 | 🟡 起草中 |

---

## 3. DGPU 系列（dGPU 应用架构）

> 对应三视角架构文档：`docs/designs/{dgpu-board,dgpu-soc,dgpu-driver}/architecture.md`（真源 2）。

| ADR | 议题 | 状态 |
|-----|------|------|
| [ADR-DGPU-01-callback-worker-replaces-detached-threads.md](./ADR-DGPU-01-callback-worker-replaces-detached-threads.md) | CallbackWorker 替代 detached 线程 | 📋 提案 |
| [ADR-DGPU-02-lifecycle-protocol-uniform-destruction.md](./ADR-DGPU-02-lifecycle-protocol-uniform-destruction.md) | LifecycleProtocol 状态机 + 统一析构顺序 + callback nullification 协议 | 📋 提案 |
| [ADR-DGPU-03-data-driven-pcie-path-dispatch-registry.md](./ADR-DGPU-03-data-driven-pcie-path-dispatch-registry.md) | DispatchRegistry data-driven 替代 4 态 switch | 📋 提案 |
| [ADR-DGPU-04-namespace-unification-ep-cache-test-isolation.md](./ADR-DGPU-04-namespace-unification-ep-cache-test-isolation.md) | DGpuSoc 命名空间统一 + EpCache lazy cache + 测试可访问性隔离 | 📋 提案 |
| [ADR-DGPU-05-vram-storage-ownership.md](./ADR-DGPU-05-vram-storage-ownership.md) | VRAM backing 单一所有权归 DGpuBoard (vram_storage_) | 📋 提案 |
| [ADR-DGPU-06-axi-mem-bundle-boundary.md](./ADR-DGPU-06-axi-mem-bundle-boundary.md) | AxiMemBundle vs PcieTlpBundle 边界严格分离 | 📋 提案 |
| [ADR-DGPU-07-minimal-soc-evolution-seam.md](./ADR-DGPU-07-minimal-soc-evolution-seam.md) | Minimal SoC → 完整 GPU 演进 Seam 设计 (D3-D5 接口零变更) | 📋 提案 |
| [ADR-DGPU-08-abi-freeze-policy.md](./ADR-DGPU-08-abi-freeze-policy.md) | ABI 冻结策略 (23 ABI 签名级 + 二进制级 0 diff + 0 新增约束) | 📋 提案 |
| [ADR-DGPU-09-driver-visible-minimal-soc-scope.md](./ADR-DGPU-09-driver-visible-minimal-soc-scope.md) | Driver-Visible Minimal SoC 范围定义 (In Scope / Out of Scope) | 📋 提案 |
| [ADR-DGPU-10-backing-naming-convention.md](./ADR-DGPU-10-backing-naming-convention.md) | Backing Storage 命名约定 (owner / injected 两级) | 📋 提案 |
| [ADR-DGPU-11-timing-mode-soc-scope.md](./ADR-DGPU-11-timing-mode-soc-scope.md) | Timing-Mode (AT, cycle-approximate) SoC 与 functional-mode minimal_v1 并列共存 | ✅ 已签发 |
| [ADR-DGPU-12-soc-internal-tlm-wiring-principle.md](./ADR-DGPU-12-soc-internal-tlm-wiring-principle.md) | SoC 内部 wiring 原则 (SoC 内部 = TLM, SoC ↔ Board = 方法注入) | ✅ 已签发 |
| [ADR-DGPU-13-pnn-protocol-neutral-network.md](./ADR-DGPU-13-pnn-protocol-neutral-network.md) | PNN 协议中立通信网络范围定义 | 🟡 起草中 |
| [ADR-DGPU-14-stream-adapter-protocol-bridge-seam.md](./ADR-DGPU-14-stream-adapter-protocol-bridge-seam.md) | StreamAdapter ↔ ProtocolBridge Seam 决策 | 🟡 起草中 |
| [ADR-DGPU-15-pcie-endpoint-ip-cpptlm-archforge-boundary.md](./ADR-DGPU-15-pcie-endpoint-ip-cpptlm-archforge-boundary.md) | PcieEndpointIP 的 CppTLM / ArchForge 职责边界 —— 键面契约升格 + 已消费/零消费二分 | 🟢 Proposed |

---

## 4. X 系列（框架基础）

| ADR | 议题 | 状态 |
|-----|------|------|
| [ADR-X-SUMMARY.md](./ADR-X-SUMMARY.md) | ADR-X 系列议题决策汇总 | 🟡 汇总（多阶段） |
| [ADR-X.1-transaction-id.md](./ADR-X.1-transaction-id.md) | 事务追踪 ID 分配策略 | ✅ 已实施 |
| [ADR-X.10-parameter-framework.md](./ADR-X.10-parameter-framework.md) | Phase 3+ 参数框架 | 🟡 部分实施 |
| [ADR-X.11-config-inheritance-and-fixes.md](./ADR-X.11-config-inheritance-and-fixes.md) | 配置继承机制与 Phase 3.1 缺陷修复策略 | ✅ 已实施 |
| [ADR-X.12-python-config-generator.md](./ADR-X.12-python-config-generator.md) | Python 配置生成器设计 | 📋 提案 |
| [ADR-X.13-stub-multi-extension.md](./ADR-X.13-stub-multi-extension.md) | tlm_stub 多 Extension 升级 | ✅ 已实施 |
| [ADR-X.14-coherence-domains-stub.md](./ADR-X.14-coherence-domains-stub.md) | Mark `coherence_domains` field as stub | ✅ Accepted |
| [ADR-X.15-simmodule-exposed-port-data-path.md](./ADR-X.15-simmodule-exposed-port-data-path.md) | SimModule 暴露端口的真实数据通路径接入 | ✅ Accepted |
| [ADR-X.16-router-local-port-terminal-credit.md](./ADR-X.16-router-local-port-terminal-credit.md) | Router LOCAL 端口不参与 downstream credit 流控 | ✅ Accepted |
| [ADR-X.17-module-param-read-declares.md](./ADR-X.17-module-param-read-declares.md) | 模块参数的「读取即声明」机制（内联加载 + 消费即登记，不使用宏） | 🟢 Proposed |
| [ADR-X.18-tlm-unit-forward-direction-contract.md](./ADR-X.18-tlm-unit-forward-direction-contract.md) | TlmUnit 转发与方向契约 | ✅ Accepted |
| [ADR-X.19-tlm-module-legacy-removal.md](./ADR-X.19-tlm-module-legacy-removal.md) | 移除 Legacy V2 遗留基类 `TLMModule`，子事务 TID 契约抽为框架层自由函数 | ✅ Accepted |
| [ADR-X.2-error-handling.md](./ADR-X.2-error-handling.md) | 错误处理策略（最终确认版） | ✅ 已确认 |
| [ADR-X.20-tlm-unit-transaction-kernel.md](./ADR-X.20-tlm-unit-transaction-kernel.md) | TlmUnit 事务层内核（Packet 边界 + 单元内事务账本 + 分层时序） | ✅ Accepted |
| [ADR-X.21-tlm-unit-packet-plane-contract.md](./ADR-X.21-tlm-unit-packet-plane-contract.md) | TlmUnit 外部 Packet 平面契约（复用装配 + 边界硬化） | ✅ Accepted |
| [ADR-X.22-tlm-unit-assembly-surface-contract.md](./ADR-X.22-tlm-unit-assembly-surface-contract.md) | TlmUnit 装配面契约（端口注册时机 / 装配后接线 / 连接引用分层） | ✅ Accepted |
| [ADR-X.23-tlm-unit-port-ownership-lifecycle.md](./ADR-X.23-tlm-unit-port-ownership-lifecycle.md) | 端口所有权与生命周期契约（`PortManager` 自建端口归属 + 端口寿命边界） | ✅ Accepted |
| [ADR-X.24-module-group-assembly-scope.md](./ADR-X.24-module-group-assembly-scope.md) | `ModuleGroup` 装配域隔离与按 owner 归属（F-14 全量修复决策） | ✅ Accepted |
| [ADR-X.25-tlm-unit-general-infrastructure.md](./ADR-X.25-tlm-unit-general-infrastructure.md) | TlmUnit 通用逻辑/IP 模块基础设施（端口/事务运行时/层次拓扑契约） | ✅ Accepted |
| [ADR-X.3-reset-strategy.md](./ADR-X.3-reset-strategy.md) | 复位策略 | 📋 待确认 |
| [ADR-X.4-plugin-system.md](./ADR-X.4-plugin-system.md) | 插件系统 | ✅ 已实施 |
| [ADR-X.5-build-system.md](./ADR-X.5-build-system.md) | 构建系统 | ✅ 已实施 |
| [ADR-X.6-transaction-integration.md](./ADR-X.6-transaction-integration.md) | TransactionContext 与现有 Packet/Extension 整合方案 | ✅ 已实施 |
| [ADR-X.7-transaction-handling.md](./ADR-X.7-transaction-handling.md) | 模块与框架层交易处理职责划分 | ✅ 已实施 |
| [ADR-X.8-fragment-handling.md](./ADR-X.8-fragment-handling.md) | 细粒度分片交易处理与 TLM/RTL 职责分离 | ✅ 已确认 |
| [ADR-X.9-port-type-system.md](./ADR-X.9-port-type-system.md) | Phase 3+ 端口类型系统 | ✅ 已实施 |

---

## 5. 其他

| ADR | 议题 | 状态 |
|-----|------|------|
| [ADR-INC-01-incorporate-parent-late-binding.md](./ADR-INC-01-incorporate-parent-late-binding.md) | ApuSoC::incorporate_parent 真实 Late-Binding 语义 | ✅ 已实施 |
| [ADR-LIB-01-cpptlm-library-python-higher-cluster-factories.md](./ADR-LIB-01-cpptlm-library-python-higher-cluster-factories.md) | cpptlm.library Python 高级复合 Cluster 工厂 API | ✅ 已实施 |
| [ADR-METRIC-01-cputlm-cache-memory-telemetry.md](./ADR-METRIC-01-cputlm-cache-memory-telemetry.md) | CPUTLM/CacheTLM/MemoryTLM Telemetry 统计收集框架 | ✅ 已实施 |
| [ADR-NV-01-gpu-soc-architecture-target.md](./ADR-NV-01-gpu-soc-architecture-target.md) | gpu_soc 独立 SoC 仿真目标 | ✅ 已确认 |
| [ADR-NV-02-phase8b-d1-strategy.md](./ADR-NV-02-phase8b-d1-strategy.md) | Phase 8.B D1-Lite 渐进策略——基于 PTX-EMU 真实接口 | ✅ 已确认 |
| [ADR-P1-TEMPLATE.md](./ADR-P1-TEMPLATE.md) | 混合仿真架构 P1 级决策 | ✅ 已确认 |

<!-- END ADR INDEX (generated) -->

---

## 6. 归档与取代

### 6.1 本仓内已被取代（Active 取代链）

| 被取代 ADR | 取代者 | 取代范围 | 依据（各 ADR `## Status Update`） |
|-----------|--------|---------|----------------------------------|
| [ADR-X.1-transaction-id.md](./ADR-X.1-transaction-id.md) | `ADR-X.20` D2/D4 | 身份载体与分配机制 | 2026-12-02 SU |
| [ADR-X.6-transaction-integration.md](./ADR-X.6-transaction-integration.md) | `ADR-X.20` D2/D4 | 身份载体与分配机制 | 2026-12-02 SU |
| [ADR-X.7-transaction-handling.md](./ADR-X.7-transaction-handling.md) | `ADR-X.20` D2 | 子事务 id 空间（2026-12-16 正式退役） | 2026-12-02 / 2026-12-16 SU |
| [ADR-X.8-fragment-handling.md](./ADR-X.8-fragment-handling.md) | `ADR-X.20` D9 | 部分：Bundle 侧三字段退役；§3 标识语义仍有效 | 2026-12-02 SU |

> 详见 [ADR-X-SUMMARY.md](./ADR-X-SUMMARY.md)「被取代于」列；上述四份正文保留（ADR 不可变），效力以取代者为准。

### 6.2 跨仓 ADR（不在本仓 `docs/adr/`，仅引用）

| 外部 ADR | 所在仓 | 说明 |
|----------|--------|------|
| `ADR-088`（§D5 23 ABI 冻结） | UsrLinuxEmu（Hub） | 本仓多处引用（`AGENTS.md` / `ADR-DGPU-08` / `CHANGELOG.md` 等），⛔ 本仓无该文件正文 |
| `ADR-SOC-01` ~ `ADR-SOC-27`（27 份） | ArchForge | 本仓 `docs/soc_arch/` 仅占位，见 ArchForge `docs/adr/` |

### 6.3 已归档（物理文件在 `docs-archived/adr/`，**不再维护**）

| 原 ADR | 归档位置 | 取代者 |
|--------|---------|--------|
| ADR-X.15-cpptlm-v3-dgpu-extract | `docs-archived/adr/` | ADR-SOC-06 MVP 切片（迁 ArchForge） |
| ADR-X.16-cpptlm-v05-redo | `docs-archived/adr/` | ADR-SOC-06 MVP 切片（迁 ArchForge） |
| ADR-SOC-01 ~ ADR-SOC-27（27 份） | `docs/soc_arch/` 占位 → ArchForge 仓 | 见 ArchForge `docs/adr/` |

> ⚠️ **ADR 不可变**：本仓 `docs/adr/**` 的决策内容**不可单方面修改**。
> 变更决策须新开 ADR 走「取代」流程（`Parent: superseded by ADR-NNN` + Status Update）。

---

## 7. 抽取契约（判据面）

> **本节是「未来闸」的判据定义** —— 生成器与闸**必须**按本节实现；⛔ **改本节 = 改判据面** ⇒ 须走授权（同 `ADR-CEP-11` 协议版本锁定之判据面处置）。
> **本契约的全部要素均已按 63 份 ADR 实测反推验证**（2026-11-19）⇒ 落地即零歧义。

### 7.1 状态源行（二选一，顺序固定）

| 优先级 | 形态 | 命中数 |
|:--:|------|------:|
| 1 | `^> **状态**: X`（行内） | 59 |
| 2 | `^## Status` 之后首个非空行（章首） | 4（`ADR-X.14` ~ `ADR-X.17`） |

⛔ **两者皆无 ⇒ fail loud**（rc ≠ 0，指名文件 + 原行）；⛔ **不得静默跳过**（跳过 ⇒ 索引少行 ⇒ 恰是判据①要抓的漂移）。

### 7.2 词表（封闭集，9 项 + 1 同义词）

`已签发` · `已实施` · `已确认` · `Accepted` · `Proposed` · `起草中` · `部分实施` · `提案`（≡ **`提议`**）· `待确认`

> ⚠️ **完备性依据（2026-11-19 全量实测）**：对 63 份 ADR 的状态源行逐个扫描 ⇒ **61 份直接命中** + **1 份同义词命中**（`ADR-DGPU-10` 的「📋 **提议**」≡ `提案`）+ **1 份豁免**（`ADR-X-SUMMARY`）。⇒ 词表对当前语料**闭合且满射**，无未覆盖状态。
> 同义词入表**不是新增状态类** —— `提议` 与 `提案` 共用同一规范标签 `📋 提案`（⛔ 不引入第二个判据）。

- **取词规则**：在源行内扫描词表命中项 ⇒ 取**最后一个**命中（时间顺序语义：后写者为准）。
  ⇒ 覆盖 `ADR-CEP-20`（`🟡 **Proposed**✅ **已签发**(...)` ⇒ `已签发`）。
- **归一化**：词 → 规范短标签；**emoji 由词决定**，⛔ **不取源行 emoji** ⇒ 覆盖 `ADR-DGPU-15`（`✅ **Proposed**` ⇒ `🟢 Proposed`）。
- ⛔ **词表未命中 ⇒ fail loud**（指名文件 + 原行）。
- ⚠️ **显式豁免表**：当前 **1 项** —— `ADR-X-SUMMARY.md`（**汇总文档**，其状态是多阶段进度叙述「Phase 3.1 已完成，Phase 3.2 待实施，Phase 3.3 部分落地」，不属决策状态词）。
  **豁免须逐条写明理由**；**新增豁免 = 判据面变更 ⇒ 走授权**；豁免总数 **上限 1**（现状）。

### 7.3 议题列

= ADR 本体 **H1 去掉 `ADR-<编号>:` 前缀**（正则 `^ADR-[A-Za-z0-9.-]+:\s*` ⇒ **63/63** 可剥；⛔ 须允许连字符，否则 `ADR-CEP-00:` 这类剥不掉）。

### 7.4 份数列（判据①按系列分解）

| 系列 | 分类规则 | 实测 |
|------|--------|-----:|
| CEP | `ADR-CEP-*`（含 `NUMBER-MAP` 编号表） | 24 |
| DGPU | `ADR-DGPU-*` | 15 |
| X | `ADR-X*`（含 `ADR-X-SUMMARY.md`） | 18 |
| 其他 | 其余（`INC` / `LIB` / `METRIC` / `NV` / `P1-TEMPLATE`） | 6 |
| **合计** | | **63** |

判据① = **逐系列**：实际 glob 计数 == 索引表行数 == 统计表该行「份数」cell == 合计 cell。
⛔ **只查合计会漏检**（「加了行忘改两个 cell」）。

### 7.5 闸的三合一判据（目标形态，owner: builder）

1. 实际 `ADR-*.md` 数 == 索引自述份数 == 索引表行数（**逐系列**，见 §7.4）
2. 每份 ADR 的索引「状态」== 按 §7.1~§7.2 对其本体的**确定性抽取**结果
3. 生成器 `--check` rc=0（幂等：连跑 2 次逐字相同）

⛔ **判据②比的不是「索引格 vs ADR 原文」**，而是「索引格 vs **同一抽取函数**的结果」⇒ 抽取函数唯一即判据唯一。
⚠️ **反向 fixture 必需**（本仓纪律「新增闸须附决定性变异」）：至少 4 个变异 —— 改 1 份 ADR 状态 ⇒ ②红；加 1 份未登记 ADR ⇒ ①红；删 1 行索引 ⇒ ①红；改合计 cell 不改表 ⇒ ①红。
⚠️ fixture **必须跑在拷贝根上**（`scripts/test/cep_gate_harness.py` 模式）—— ⛔ 不得改工作树真 ADR（`ADR-CEP-*` 全在 M1 冻结面内，中途崩溃会留下 red 工作区）。

---

## 8. 状态标签口径

| 标签 | 含义 |
|------|------|
| ✅ 已签发 / Accepted | 决策已定稿并签发，正文不可变 |
| ✅ 已实施 | 决策对应的能力已落地（实施状态可能另有跟踪文档） |
| ✅ 已确认 | 早期决策，确认但无独立签发流程 |
| 🟢 Proposed | 决策已作出，待实施 / 待立项 |
| 🟡 起草中 / 部分实施 | 文档未定稿，或决策已作出但仅部分落地 |
| 📋 提案 / 待确认 | 尚未形成决策 |

---

**维护**: architect（决策内容）· builder（索引同步）
