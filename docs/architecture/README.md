# 架构设计文档 (通用基础架构)

> **版本**: 1.3
> **最后更新**: 2026-11-11 (v1.5 — **CEP 文档治理收口**（台账 Entry #333 ~ #339）：07 号 总纲 1440 → 648 行 + **9 篇 CEP 子文档**(per Entry #341 归位 14 号)+ 状态标记刷新)
> **变更**: 与 `docs/designs/` 分工明确（dGPU 应用架构已迁出）+ 真源 1 (通用基础架构) 索引同步

> **⚠️ v0.4 X-11 cross-ref**: 本目录是 AGENTS.md §DOC HYGIENE 真源原则定义的"真源 1" (通用基础架构唯一真源). 文档状态与正文严格同步是治理成功的必要条件 (per critic 评审 B1+B2 BLOCKER). 任何修订必须先改这里 + 同步索引 (本 README) + 同步 ADR (docs/adr/) + 同步调研 (docs/research/).

---

## 目录职责分工

| 目录 | 内容 | 受众 |
|------|------|------|
| **`docs/architecture/`**（本目录） | **真源 1 通用基础架构** (事务、错误、复位、拓扑、metrics、可视化) | 跨模块开发者 |
| **[`../designs/`](../designs/)** | **真源 2 dGPU 应用架构** (Board 内部 + SoC 业务 + Driver 接口 三视角) | dGPU 模块开发者 + driver 编写者 + 评审者 |

**判断标准**：
- 涉及 dGPU 专用模块（DGpuBoard / PcieEndpointIP / GMMU / SDMA / PcieMemoryDevice / PcieConfigSpace）→ `docs/designs/` (真源 2)
- 涉及通用 TLM/框架/事务/错误/复位/拓扑/可视化 → `docs/architecture/` (真源 1)
- 不确定时优先放 `docs/architecture/`（基础架构优先稳定）

---

## 架构文档列表

### 核心架构（通用基础架构）

| 文档 | 状态 | 说明 |
|------|------|------|
| [01-hybrid-architecture-v2.1.md](./01-hybrid-architecture-v2.1.md) | ✅ v2.1.10 已批准 | 混合仿真架构 v2.1 (L1-L6 6 层框架真源, per [06 §2.1](./06-inter-module-network.md) 严格对齐) |
| [02-transaction-architecture.md](./02-transaction-architecture.md) | ✅ v2.1 已批准 | 交易处理架构 |
| [02-complex-topology-architecture.md](./02-complex-topology-architecture.md) | ✅ 已批准 | 复杂拓扑实现架构 (RT 桥接, per [06 §0.3](./06-inter-module-network.md) 边界标注) |
| [03-error-debug-architecture.md](./03-error-debug-architecture.md) | ✅ v1.0 已实施 | 错误与调试架构 (ErrorCategory + ErrorContextExt + DebugTracker, 2026-10-19 状态对齐) |
| [04-reset-checkpoint-architecture.md](./04-reset-checkpoint-architecture.md) | ✅ v1.0 已实施 | 复位与快照架构 (ResetConfig + save_snapshot, 2026-10-19 状态对齐) |
| [06-inter-module-network.md](./06-inter-module-network.md) | 🟡 **v0.4 修订中** (2026-10-19) | 模块互联网络协议中立基线 + Bundle 二分类 + Python 拓扑契约 (详化 01 §1.1 6 层 + §1.2 Bundle 命名 + §4.7 simulation_mode, 双向 cross-ref) |
| [06-bis-coherence-as-network-extension.md](./06-bis-coherence-as-network-extension.md) | ⛔ **已被 07 号 supersede** · 历史保留 (2026-10-21) | Coherence 演进 seam 详化 (与 06 §15 + ArchForge coherence-protocol.md 跨仓引用, 不重发明) |
| [07-coherence-exploration-platform.md](./07-coherence-exploration-platform.md) | ✅ **v0.2 治理收口** (2026-11-11) | Coherence Exploration Platform (CEP) 一致性互联仿真平台 — **总纲(唯一入口)**: 6 层架构 + canonical 10 流 + **§4 66 条守门 invariant(编号位 67 / 15 组,定义处)** + 演进路线 (per `ADR-CEP-00` 整合 **22 份 NN 编号 ADR** —— 口径 = `ADR-CEP-*` **24 个文件** − `00A` 锚点表 − `NUMBER-MAP` 编号表 ⇒ **22**;⚠️ 与「文件数 24」/「含 `00A` 的 23」是**不同口径,均正确**,⛔ 勿当漂移"修正"), **与 01 §1.1 L1-L6 正交**) · **9 篇 CEP 子文档见 [`cep/`](./cep/)**(按层 8 篇 + `parity-baseline.md`) · ⛔ **本文不承载实施状态**(→ 台账 `§4.0` / `§4.0-a` / `§6.2` / `§11`)、⛔ **不承载架构决策**(→ `docs/adr/ADR-CEP-*.md`);10 则历史 SU 已收敛为**归宿指针**(per 台账 Entry #339) |
| ↳ [`cep/stub-cache-core.md`](./cep/stub-cache-core.md) | ✅ 子文档 | 第 1 层:Stub Cache Core(§3.2 RN 侧投影 / §3.3 协议无关性) |
| ↳ [`cep/coherence-interface.md`](./cep/coherence-interface.md) | ✅ 子文档 | 第 2 层:Coherence Interface(§3.1 canonical 10 流 / §5.4 Bundle 约束) |
| ↳ [`cep/protocol-engine.md`](./cep/protocol-engine.md) | ✅ 子文档 | 第 3 层:Protocol Engine 与协议适配(§5.1 含 **5.1.5 转移表真源判定式**) |
| ↳ [`cep/directory-ordering.md`](./cep/directory-ordering.md) | ✅ 子文档 | 第 4 层:Directory & Ordering Plane(§5.2) |
| ↳ [`cep/collective-plane.md`](./cep/collective-plane.md) | ✅ 子文档 | 第 5 层:Fabric Collective Plane(§5.3) |
| ↳ [`cep/fabric-transport.md`](./cep/fabric-transport.md) | ✅ 子文档 | **第 6 层:传输层**(§6.3 装配 seam + **§6.3.1「经网络」定义 / J-9 拓扑分档**) |
| ↳ [`cep/simulation-and-experiment.md`](./cep/simulation-and-experiment.md) | ✅ 子文档 | 仿真语义 + 实验输出协议(§6.1/6.2/6.4 + §7 含 **7.2.2「全绿」两级**) |
| ↳ [`cep/core-traffic-gen.md`](./cep/core-traffic-gen.md) | ✅ 子文档 | Core / TrafficGen 主干(决策载体 = `ADR-CEP-19` SU 2026-11-11 的 ASM-1/3/4/7/8/9 + 既有 SU 的另 5 条;「经网络」定义 = `fabric-transport.md` §6.3.1) |
| ↳ [`cep/parity-baseline.md`](./cep/parity-baseline.md) | ✅ 子文档 | **H7 对拍基准规格**(R7 / H7 / M3):三选项对比 + 裁决(**gem5 Ruby 主基准**)+ 对拍手段(P-1 ~ P-5 判据 + 4 类失配归因)+ 已知结构性差异;**指定 ≠ 实测** ⇒ H7 仍未验证 · 2026-11-11 由顶层 `14-…` 归位(per 台账 Entry #341) |
| [08-metrics-collection-framework-v2.2.md](./08-metrics-collection-framework-v2.2.md) | ✅ v2.2.0 已实施 | 性能指标收集框架 (histogram + stats + streaming_reporter, 2026-10-19 状态对齐) |
| [09-topology-visualization-pipeline.md](./09-topology-visualization-pipeline.md) | 🟡 v2.0 草案 | 配置生成 + 可视化架构 (Python `cpptlm/visualization/` + dashboard, 2026-10-19 状态复核**回退**, per critic 评审 B4: 关联 ADR-X.12 仍未签发) |
| [10-topology-generation-management-system.md](./10-topology-generation-management-system.md) | ✅ v3.0 已批准 | 拓扑生成管理系统 (mesh_cluster / ring_cluster + JSON Schema) |
| [11-coherence-domain-readiness.md](./11-coherence-domain-readiness.md) | 🟡 早期 readiness 评估 | 一致性域准备状态 (ARCH-011, 与 06-bis v0.3 实施蓝图范围正交, 2026-10-19 加 cross-ref) |
| [12-topology-gap-analysis.md](./12-topology-gap-analysis.md) | ✅ v1.1 已批准 | 拓扑差距分析 (审查修正版) |
| [13-dashboard-integration.md](./13-dashboard-integration.md) | ✅ v2.0 已批准 | Dashboard 集成 (FastAPI + RunContext + Monaco Editor) |
| [15-tlm-unit-architecture.md](./15-tlm-unit-architecture.md) | 🟡 v0.5（P1~P5 已实施；P6 规划中） | TlmUnit 事务层内核（Packet 边界 + 单元内事务账本 + 分层时序；决策源 `ADR-X.20`/`ADR-X.25`，Accepted） |
| [16-tlm-unit-subtopology-system-design.md](./16-tlm-unit-subtopology-system-design.md) | 🟡 v0.5 部分实施（D1/D3-α/D4/D5 已归档；V16 8/8；P5 已归档 2026-12-20；余 D3-β/D6/P6） | 基于 TlmUnit 的业务系统拓扑构建：双端口平面 + 可复用子拓扑蓝图契约 + 实例级端口数 + Packet 装配；承接已作废的 BlueModule 计划 |
| [18-tlm-unit-blueprint-registry-design.md](./18-tlm-unit-blueprint-registry-design.md) | ✅ v0.4 已实施并归档（2026-12-18；7/7 AC PASS） | TlmUnit 类型级蓝图注册表与多实例隔离设计（D5 / V16-6）：`ModuleFactory` 静态蓝图注册表 + R3 单槽容器解析 + 同蓝图 ≥2 实例状态/端口隔离判据 |
| [19-tlm-unit-leaf-shell-pilot-design.md](./19-tlm-unit-leaf-shell-pilot-design.md) | ✅ v0.2.1 已实施并归档（2026-12-20；8/8 AC PASS；`cpptlm-tlm-unit-p5-leaf-shell-pilot`） | TlmUnit 叶子壳化试点设计（P5）：`CacheTLM` 经 `TlmUnitPacketShell` 壳化 + payload↔Bundle 业务字段映射 + `Packet::cmd` 还原 + 「Bundle 不越壳」装配守卫 |
| [20-tlm-unit-design-container-infrastructure.md](./20-tlm-unit-design-container-infrastructure.md) | ✅ v0.5 已实施并归档（2026-12-20；6 change 覆盖 V25-1~V25-18 全 AC PASS） | TlmUnit 通用逻辑/IP 模块基础设施契约：通用基类 + C++ 类型级任意 Packet 端口 + JSON 层次拓扑（任意深度/递归别名）+ 多入/自发事务/多 outstanding 运行时 + 多 bank 蓝图 + v1 零延迟边界（V25-1~V25-18：基础设施 + 典型逻辑模块 + 端到端协同示例，能力阶梯 L0~L3） |
| [21-stream-bundle-leaf-design.md](./21-stream-bundle-leaf-design.md) | ✅ 已实施并归档（2026-12-29；13/14 AC PASS，AC-13 partial） | Stream Bundle 叶子层详细契约（L1/L2/L3 + Backend 组合 + CppHDL MemMapped 5 流首刀；决策源 `ADR-X.26` Accepted） |
| [22-tlm-unit-traffic-generator-design.md](./22-tlm-unit-traffic-generator-design.md) | 🟡 起草中（2026-12-31；未立项） | TlmUnit 流量发生器设计契约（双层职责边界 + Bundle 平面三相协议与相位级写者表 + **壳级桥接每拍步骤表** + 身份/账本与 `id` 租约池 + master 叶 FSM + 参数面 + 模型档与**跨模型事务层一致性** + **场景矩阵**（S 系列，清单见 doc22 §12）+ 未裁决清单 A/B 两组（开放 U2/U8/U12 与 U9/U10/U13/U14，已闭合 U1/U3/U4/U5/U6/U7，U11 并入 U9）；决策源 `ADR-X.29` / `ADR-X.30`） |
| ~~14-sm-operand-supply-design-target.md~~ | ➡️ **已迁 ArchForge** | **SM 操作数供给下一代架构设计目标（OSF：MCOS / ERW / WABR / SOP）** — 2026-10-27 迁至【ArchForge 仓】`docs/architecture/33-sm-operand-supply-design-target.md`（🟡 设计目标声明，非现状真相，**未经 Oracle/ADR 评审**）；配套证据【ArchForge 仓】`docs/research/SM/CudaCore/`（SYNTHESIS + 8 篇解析）。**本仓不再保留副本**（silicon 侧真源在 ArchForge；真源 1 只描述 CppTLM 现状） |

### 编号说明（`02` / `06` 双占）

本目录存在**两组编号重名**，均为**历史沿革**所致，**文件名不再变更**（已被已签发 ADR 按路径引用，改名会破坏不可变决策的自足性）：

| 编号 | 文件 A | 文件 B | 消歧口径 |
|------|--------|--------|---------|
| **02** | `02-transaction-architecture.md`（交易处理） | `02-complex-topology-architecture.md`（复杂拓扑实现） | 引用时**写全文件名**，不写「02 号」 |
| **06** | `06-inter-module-network.md`（模块互联网络 · **现行基线**） | `06-bis-coherence-as-network-extension.md`（Coherence 演进 seam · **已被 07 号 supersede**） | 引用时**写全文件名**；现行基线指 `06-inter-module-network.md` |

> ⚠️ 引用 `06` 时若只写「06 号」，读者无法区分二者 —— **一律写全文件名**。

### 决策汇总

| 文档 | 说明 |
|------|------|
| [P0_P1_P2_DECISIONS.md](./P0_P1_P2_DECISIONS.md) | P0/P1/P2 核心决策汇总 (✅ 已全部确认) |
| [FRAGMENT_MAPPER_DECISIONS.md](./FRAGMENT_MAPPER_DECISIONS.md) | FragmentMapper 决议 (✅ 已确认) |
| [topology-editor-framework-decision.md](./topology-editor-framework-decision.md) | 拓扑编辑器前端框架决策 (✅ 已决策, Svelte 推荐, TD-004) |

### 示例代码

| 目录 | 内容 |
|------|------|
| [examples/bundles/](./examples/bundles/) | Bundle 定义示例 |
| [examples/tlm/](./examples/tlm/) | TLM 模块示例 |
| [examples/rtl/](./examples/rtl/) | RTL 模块示例 |
| [examples/framework/](./examples/framework/) | 框架示例 |

---

## 已迁移文档（2026-09-26）

| 原路径 | 新路径 | 原因 |
|--------|--------|------|
| ~~`14-dgpu-board-ideal-arch.md`~~ | [`../designs/dgpu-board/architecture.md`](../designs/dgpu-board/architecture.md) | DGpuBoard 是 dGPU 专用模块，迁至 `docs/designs/dgpu-board/` |

## 已归档文档（2026-10-19 docs/architecture/ 重新规划 + 真源原则治理；2026-12-24 新增 TlmUnit PoC 退役归档）

> **注**: 删除线内的路径仅作历史记录, **不构成 markdown 链接** (per `docs/architecture/README.md` v1.2 治理). 实际归档路径以"归档路径"列为准.

| 原文档名 | 归档路径 | 原因 |
|--------|---------|------|
| ~~`01-hybrid-architecture-v2.md`~~ (v2.0) | [../archive/architecture/01-hybrid-architecture-v2-archived-2026-10.md](../archive/architecture/01-hybrid-architecture-v2-archived-2026-10.md) | v2.0 已被 v2.1.10 完全替代 (新增 §1.1 通信框架层 + §1.2 Bundle 命名 + §4.7 ImplMode), 真源原则 v0.4 不允许"已 supersede"留在真源目录 |
| ~~`05-packet-semantic-network.md`~~ | [../archive/architecture/05-packet-semantic-network-archived-2026-10.md](../archive/architecture/05-packet-semantic-network-archived-2026-10.md) | Packet 语义早期方案, 立场与 01 §1.1 + [06 §2.5](./06-inter-module-network.md) 对立; 调研价值 (Packet 字段分类 + Gem5 MessageBuffer 锚点) 被 06 §2.5 + 01 §1.1 继承 |
| ~~`10-tgms-specifications.md`~~ | [../archive/architecture/10-tgms-specifications-archived-2026-10.md](../archive/architecture/10-tgms-specifications-archived-2026-10.md) | 与 [10-topology-generation-management-system.md](./10-topology-generation-management-system.md) v3.0 范围重复, 后者是统一真源; ARCH-010 §8.2 已修正引用至归档路径 |
| ~~`2026-05-12-unified-visualization-platform.md`~~ | [../archive/architecture/unified-visualization-platform-2026-05-12-archived-2026-10.md](../archive/architecture/unified-visualization-platform-2026-05-12-archived-2026-10.md) | 发布次日被 [13-dashboard-integration.md](./13-dashboard-integration.md) v2.0 已批准覆盖 |
| ~~`fastapi-migration-plan.md`~~ | [../archive/architecture/fastapi-migration-plan-archived-2026-10.md](../archive/architecture/fastapi-migration-plan-archived-2026-10.md) | FastAPI 迁移已实施完成, 当前 Python 工具链已迁至 `cpptlm/visualization/` (FastAPI) + `cpptlm/config/` (Pydantic) |
| ~~`17-tlm-unit-poc-verification.md`~~ | [../archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md](../archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md) | TlmUnit PoC 验证方案（§6 P 判据的作者源）—— PoC 代码面与 spec 已随 change `cpptlm-tlm-unit-retire-poc` 退役（2026-12-24），§6 判据按退役 `design.md` §3 四类处置（`migrated` / `covered` / `drop` / `superseded`，⛔ 非全部迁移）；§5 裁决 3/4 已升格 [ADR-X.18](../adr/ADR-X.18-tlm-unit-forward-direction-contract.md)（Accepted）⇒ 不再是活跃契约载体；⛔ **归档而非删除** —— 本文是 `ADR-X.18` 声明的**载体文档**（其 §6 P0 节 = 该 ADR 的实施判据），保留全文以维持决策链可追溯；⚠️ 仍有 **V17-17 / V17-21** 两条未勾判据，`deferral-rationale` 仅关闭本轮审计、复核义务延续至 2027-03-22，归档**不代勾不勾销** |

## 已迁出文档（2026-10-19 按 docs/architecture/README.md 分工迁出至 docs/designs/）

> **注**: 删除线内的文件名仅作历史记录, **不构成 markdown 链接**. 实际迁出路径以"迁出路径"列为准.

| 原文档名 | 迁出路径 | 原因 |
|--------|---------|------|
| ~~`14-pcie-tlp-wire-format.md`~~ | [../designs/dgpu-soc/14-pcie-tlp-wire-format.md](../designs/dgpu-soc/14-pcie-tlp-wire-format.md) | 主题是 PCIe Controller 板级接口 (dGPU 应用架构), 不在通用基础架构 (per README.md 分工) |
| ~~`多层次混合仿真.md`~~ | [../designs/dgpu-soc/multi-level-hybrid-simulation.md](../designs/dgpu-soc/multi-level-hybrid-simulation.md) | 主题是 GPGPU 多层 SimModule 容器 (dGPU 应用架构), 不在通用基础架构 |

---

## 推荐阅读顺序

1. 01-hybrid-architecture-v2.1 - 整体架构 (真源 1 基线)
2. 06-inter-module-network - 模块互联网络 (协议中立基线, 2026 修订主线)
3. 06-bis-coherence-as-network-extension - Coherence 演进 seam (06 §15 详化)
4. **07-coherence-exploration-platform - CEP 一致性互联仿真平台 (06-bis successor, 2026-10-20 新增)**
5. 02-transaction-architecture / 03-error-debug / 04-reset-checkpoint - 基础子架构

---

## 相关资源

- **dGPU 应用架构入口**: [`../designs/README.md`](../designs/README.md)
- **AGENTS.md §DOC HYGIENE 真源原则**: [4 层文档模型 + 真源 1/2/3](../../AGENTS.md#真源原则-single-source-of-truth-2026-10-19-确立)
- **ADR 索引**: [`../adr/README.md`](../adr/README.md)
- **调研附属**: [`../research/AGENTS.md`](../research/AGENTS.md)

---

**维护**: CppTLM 开发团队
