# Roadmap

> **最后更新**: 2026-10-27 (v1.5-planner 增量, **队列 #6 归档 + 队列 #7 转正后的口径回填**;per `obj-cep-platform` **Entry #80 / #81** —— 队列 #6 `cpptlm-cep-moesi-gpu-adapter` 完成归档释放 KPI slot + 队列 #7 `cpptlm-cep-cohif-carrier` 转正占 1 slot;**不改排期**,排期真源 = `obj §4.0`;载体分工与状态更新协议见 `obj §4.7`,入口见 §4.7.4)
> **真源原则**: 本文件代表项目长期路线图 (rdd-workflow 主文档), **真源 1 (docs/architecture/)** 与 **真源 2 (docs/designs/)** 是技术真源, 本文件是协调真源
> **OpenSpec KPI 政策**: per AGENTS.md §DOC HYGIENE line 420, **当前真实 baseline = 2/3**（⛔ 历史 KPI 流水已移入本文件末「KPI 历史快照」小节；权威台账见 `obj-cep-platform.md` §11）
> **rdd-planner owns**: `.rddf/roadmap/{objectives,features,phases}/*.md` + `.rddf/improvements/*.md`(唯一写入方, per ADR-0028 + ADR-0054 D5)
> **阶段状态真源**: 本文件的 **Phase Skeleton** 是阶段级状态的唯一真源。`.rddf/state/roadmap-state.json`(rdd-workflow 遗留,2026-08-25 初始化)已于 2026-10-27 **删除** —— 实测全仓**无任何脚本 / 代码读取**它,且其内容(`current_phase=phase-1` / `phase-1=in_progress`)与本文件直接矛盾(phase-1 已 completed、phase-9 active、phase-10 in-progress);保留即制造**第二份阶段状态真源**,违 `obj §4.7.1` 载体分工(一个状态只写一处)。
> **CEP 载体分工 / 状态更新协议**: 见 `obj-cep-platform §4.7`(objective / phase / improvement / OpenSpec change / 实施笔记 五类载体 + 状态机 + 六步同步清单);**实施路径排队真源** = 同文件 §4.0

## Phase Skeleton

| Phase | Theme | Status | Started | Done |
|-------|-------|--------|---------|------|
| phase-1 | 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成 | completed | 2026-04 | 2026-10 |
| phase-2 | GPGPU 多层 SimModule + ApuSoC 顶层容器 | completed | 2026-06 | 2026-08 |
| phase-3 | PCIe EP 链路层 + 编码 + PHY (Phase 1-3 微架构) | completed | 2026-03 | 2026-09 |
| phase-4 | PCIe EP SR-IOV VF Pool (Phase 4 微架构) | completed | 2026-08 | 2026-10 |
| phase-5 | PCIe EP AXI Stream Adapter + AXI4Mapper (Phase 5-6 微架构) | completed | 2026-09 | 2026-10 |
| phase-6 | PCIe EP Host Bypass + RC + 整合交付 (Phase 7-8 微架构) | completed | 2026-10 | 2027-02 |
| phase-7 | D-AXI Driver-Visible Minimal SoC v1.4 | completed | 2026-09 | 2026-09 |
| phase-8 | timing-mode SoC v0.5 (per ADR-DGPU-11) | completed | 2027-02 | 2027-02 |
| phase-9 | dGPU Phase 2/3: ControlHub + 06 v0.4 + 06-bis + 5 active changes | active | 2026-10 | — |
| **phase-10** | **Coherence Exploration Platform (CEP) — 协议中立一致性互联仿真平台** | **in-progress** | **2026-10** | **—** |
| **phase-12** | **工程健康度与技术债治理 (Health / Debt Remediation)** | **active** | **2026-12** | **—** |

<!-- AUTO-INDEX -->

### Phases

- `phase-1` — 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成 · completed
- `phase-2` — GPGPU 多层 SimModule + ApuSoC 顶层容器 · completed
- `phase-3` — PCIe EP 链路层 + 编码 + PHY (Phase 1-3 微架构) · completed
- `phase-4` — PCIe EP SR-IOV VF Pool (Phase 4 微架构) · completed
- `phase-5` — PCIe EP AXI Stream Adapter + AXI4Mapper (Phase 5-6 微架构) · completed
- `phase-6` — PCIe EP Host Bypass + RC + 整合交付 (Phase 7-8 微架构) · completed
- `phase-7` — D-AXI Driver-Visible Minimal SoC v1.4 · completed
- `phase-8` — timing-mode SoC v0.5 (per ADR-DGPU-11) · completed
- `phase-9` — dGPU Phase 2/3: ControlHub + 06 v0.4 + 06-bis + 5 active changes · active
- `phase-10` — **Coherence Exploration Platform (CEP) — 协议中立一致性互联仿真平台** · in-progress
- `phase-12` — **工程健康度与技术债治理 (Health / Debt Remediation)** · active

### Features

> **当前无跨 phase feature fragment** (`.rddf/roadmap/features/` 不存在). **CEP 下一阶段任务**不在此处 —— 见 [`objective-cep-platform` §13](roadmap/objectives/obj-cep-platform.md)(4 个候选 change · 串行执行序 W0~W4,per 台账 **Entry #340**). 跨 phase 改进通过 OpenSpec change + 调研附属 (`docs/research/`) 跟踪. **建特征触发条件**: phase-11 注册且 ≥2 CEP changes 跨 phase-10/11 分布时, 走 `rddf roadmap add-feature cep --phase-refs phase-10,phase-11` 评估(per oracle v0.4 路线图评审 Q1:现在建 feature 是单 phase 退化形态,零信息量)。

### Objectives

> **2026-11-27 新增（第三个跨 sprint 目标；per 用户指令「SSP × 已给定拓扑（或拓扑模板）→ 具体拓扑 JSON（bridge 绑定 + 协议参数填充 + 生成插件）→ 端到端仿真」+「先不要考虑 ArchForge 越权，本仓先做完整端到端示例含拓扑骨架示例，供 ArchForge 参考」）**: [`obj-cep-ssp-driven-pipeline`](roadmap/objectives/obj-cep-ssp-driven-pipeline.md) —— **SSP 驱动的合成流水线**（SSP × 模板 → 拓扑 JSON + 协议引擎 → E2E 仿真）。**3 个 change 串行** = `SYN-2`（引擎 + 模板 + 生成器 · **无依赖 · 先做**）→ `SYN-1`（SSP 可配置 + 索引文件 + `configs/cep/{std,user}/` 落点 + 冻结边界 + ≥15 处消费者迁移）→ `SYN-3`（E2E：仿真器产 4 件套 + **一个 user-defined 实例** + 3 条命令复现）。⚠️ 顺序按 metis 1 轮建议重排（SYN-2 无依赖 · 迁移高风险宜后置 · 落点形态由生成器实测反向决定）。**3 个 architect 待裁**：`SYN-D1` 落点/冻结边界 · `SYN-D2` 引擎路线 · `SYN-D3` 「仿真器 vs 实验装置」。**编号空间 = `SYN-`（本 objective 独占）**。⚠️ **权威分层纪律**：产物是**可运行的参考示例**，⛔ 不是 ArchForge 的拓扑设计真源（`ADR-CEP-00` 决策 1 未改）· ⛔ **零时序**（时序面仍属 S2 `ADR-CEP-25`）。台账指针 = `obj-cep-platform.md` §11（**Entry id 以该文件实测为准**）。
> **2026-11-26 新增（第二个跨 sprint 目标；per 用户指令「实现自定义一致性协议 + 生成瞬态态 + 真实物理链路仿真」）**: [`obj-cep-custom-protocol`](roadmap/objectives/obj-cep-custom-protocol.md) —— **CEP 用户自定义协议能力**（SSP 声明面 → 瞬态态生成 → 真实物理链路）。架构锚点 = `ADR-CEP-24`（**S1 · ✅ 已签发 2026-11-26**）+ `ADR-CEP-25`（S2 · 🟡 待起草）+ `ADR-CEP-26`（S3 · 🟡 待起草）。**唯一入口 = Q-1（F5 两维度裁决）**；⛔ `F5` 闭合前 S1 不可实施、⛔ 任何「CEP 已支持用户自定义协议」的表述均不成立。台账指针 = `obj-cep-platform.md` §11 **Entry #551**。
> **2026-10-26 更新**: 排队扩至 **13** change / **13** 季度(`moesi_gpu` / `mesif` 排入 Stage 1,per 台账 Entry #71)—— 季度跨度**见 `obj §4.6`**。
> **2026-10-27 更新**: 排队扩至 **14** change / **14** 季度(新增队列 #7 `cpptlm-cep-cohif-carrier` —— CohIf 载体,per 台账 Entry #74)—— 季度跨度**见 `obj §4.6`**。
> **2026-11-11 更新(治理收口)**: CEP 架构文档治理批 1~6 + 收口批已完成 —— 07 号 **2763 → 648 行**,15 则 Status Update **全为归宿指针**;**决策**在 `docs/adr/ADR-CEP-*.md` · **蓝图**在 `docs/architecture/`(1 主纲 + 8 子文档)· **实施状态**在本台账;**下一步 = §13 的 4 个候选 change**(⛔ 不是继续治理文档);梳理报告见 `.rddf/reviews/cep-governance-goal-scope-review.md`。
> **2026-11-11 更新**: CEP 架构文档已**按层拆分**为 **1 主纲 + 8 子文档**(主纲唯一入口 = `docs/architecture/07-coherence-exploration-platform.md`;子文档在 `docs/architecture/cep/`)—— **决策**在 `docs/adr/ADR-CEP-*.md`、**实施状态**在本台账 `§4.0` / `§4.0-a` / `§6.2` / `§11`、**操作步骤**在 `docs/guide/cep-usage.md`(per 台账 Entry #333 ~ #339)。
> **2026-10-20 已建**: [`objective-cep-platform`](roadmap/objectives/obj-cep-platform.md) — CEP 跨 **14** 季度治理叙事(季度跨度**见 `obj §4.6`**)。触发依据:`rdd-planner/SKILL.md:150` 决策表「跨 sprint 目标叙事 + 复盘台账 + deferral rationale → objective」三项全命中(per oracle v0.4 路线图评审 B5 修订:删除不存在的「预埋触发条件」表述)。§11 决策台账**持续追加**(条目数会增长 —— 实测 `grep -c "^### Entry #" .rddf/roadmap/objectives/obj-cep-platform.md`,**不要**引用转述值)。**2026-10-23 口径同步**(per Entry #22 → #25 → #26):Stage 0 已归档(2026-10-23,tasks 99/99,R10 已按 `obj §9.3` 处置)· Stage 1 准入前置 S1-1 ~ S1-7 在 **`obj §4.0` 排队表**可寻址 · change / 季度数统一 11 / 11 · **载体分工与状态更新协议 = `obj §4.7`**。**后续 objective 触发**: 出现第二个跨 sprint 复杂目标时按 rdd-planner SKILL.md:150 流程评估。

> **2026-11-14 更新(objective 归档 · 终局 Ⅲ-甲)**:[`objective-cep-platform`](roadmap/objectives/obj-cep-platform.md) 已**归档**(语义 = **⏸ 暂存归档**;`B3b-2` = **0/4 ⏭** 未变)
> **2026-12-07 新增(第四个跨 sprint 目标;TlmUnit 装配面硬化)**:[`objective-tlm-unit-assembly`](roadmap/objectives/obj-tlm-unit-assembly.md) — TlmUnit 族从契约层到装配面落地(C1 端口所有权 → C2 环检测方向 → json-assembly → M4/M5 `payload_type` → legacy-cleanup)。**实施路径 / 状态跟踪真源 = 该文件 §4 / §5**;⛔ 本文件 AUTO-SPRINT 段不是状态源。⇒ ⛔ **终态 DoD Go 仍挂起**("objective 归档" ≠ "DoD Go 已开");4 族义务随义务转移(`test/cep_b3b2_deferrals.json` + `cep_b3b2_deferral_check.sh`)⇒ 登记见 `obj §14.8` + **Entry #419**。

> **2026-12-22 新增(第五个跨 sprint 目标;TlmUnit 审计收口)**:[`objective-tlm-unit-audit-closeout`](roadmap/objectives/obj-tlm-unit-audit-closeout.md) — TlmUnit 归档后审计残余(batch 2/3):spec/test 对齐(A1~A4)→嵌套端口报错装配路径(D1)→guide/AGENTS/ONBOARDING 同步(B6~B10)+格式债(D2);D3/D4/C1 为非 change 台账项。旧 objective `objective-tlm-unit-assembly` 同日收口 `completed`(P5 + hardening C1~C4 全归档)。**实施路径 / 状态跟踪真源 = 新 objective §4 / §5**;当前 **0 active change · 0 待批准 improvement**。

> **2026-12-26 新增(第六个跨 sprint 目标;工程健康度与技术债治理)**:[`objective-cpptlm-health-remediation`](roadmap/objectives/obj-cpptlm-health-remediation.md) — **CppTLM 工程健康度与技术债治理路径**(phase-12 新建)。**修复顺序的唯一真源** = 9 条 change / 3 波:W1 同步面回归(`cpptlm-doc-ref-and-gate-repair` + `cpptlm-deprecation-attribute-enforcement`)→ W2 质量闸与测试债(`cpptlm-compiler-warning-gate` · `cpptlm-test-regression-restoration` · `cpptlm-src-coverage-gap` · `cpptlm-cep-spec-requirement-split`)→ W3 基线治理与结构债(`cpptlm-baseline-and-governance-sync` · `cpptlm-deadcode-and-naming-clarity` · `cpptlm-module-factory-decomposition`)。**严格串行**(C3 与 C9 同改 `src/core/` ⇒ 并行会让 warning 基线失效)。诊断来源 = 2026-12-25 全量健康检查(构建 546/546 · ctest 230/237 · pytest 262/262)。⛔ **phase-11 未被占用**(CEP 保留 id,见 `docs/guide/cep-usage.md:79`)。**实施路径 / 状态跟踪真源 = 该文件 §2/§9/§11**。

<!-- AUTO-SPRINT -->

## KPI 历史快照（压缩自本文件 KPI 行 · 2026-11-20 · ⛔ 非状态源）

> **为什么在这里**：这些流水原先**内联在 KPI 行里**（单行 2700~3100 字符）⇒ 违反「单行 ≤ 1000」，
> 且与行内自述「本行不堆历史快照」自相矛盾。压缩时**逐字搬迁** ⇒ ⛔ 无信息丢失、⛔ 台账 `Entry #` 号集合不变。
> 权威流水仍是 `obj-cep-platform.md` §11 的历史 Entry。
> ⛔ 本节**不是状态源**：当前值只看上方 KPI 行的「当前… = N/3」+ 实测命令。

### 压缩自原 KPI 行（`roadmap.md` 原 :5）

（`cpptlm-module-param-migrate-batch2` 于 2026-11-19 **归档** ⇒ slot 已释放,per 台账 Entry #500；
`cpptlm-config-type-registration-align` 于 2026-11-18 **归档** ⇒ slot 已释放,per 台账 Entry #487；
`cpptlm-module-param-effect-landing` 于 2026-11-18 **归档** ⇒ slot 已释放,per 台账 Entry #485；
`cpptlm-module-param-effect-landing` + `cpptlm-module-param-migrate-batch2` 于 2026-11-18 **立项** ⇒ 占 2 slot,per 台账 Entry #475/#476；
`cpptlm-nictlm-credit-flit-filter` 于 2026-11-18 **归档** ⇒ slot 已释放,per 台账 Entry #479；
`cpptlm-config-type-registration-align` 于 2026-11-18 **立项** ⇒ 占 1 slot,per 台账 Entry #480；
`cpptlm-module-param-read-declares` 于 2026-11-17 **立项** ⇒ 占 1 slot,per 台账 Entry #472；
同日 **归档** ⇒ slot 已释放,per 台账 Entry #474;`cpptlm-nictlm-credit-flit-filter` 于 2026-11-17 **立项** ⇒ 占 1 slot,per 台账 Entry #466;`cpptlm-router-buffer-size-param` 于 2026-11-17 **立项** ⇒ 占 1 slot,per 台账 Entry #467；
同日 **归档** ⇒ slot 已释放,per 台账 Entry #471;`cpptlm-nictlm-credit-flit-filter` 于 2026-11-17 **立项** ⇒ 占 1 slot,per 台账 Entry #466;`cpptlm-router-local-port-credit-exhaustion` 于 2026-11-17 **归档** ⇒ slot 已释放,per 台账 Entry #464;`cpptlm-router-credit-flit-leak-to-consumer` 于 2026-11-16 **归档** ⇒ slot 已释放,per 台账 Entry #457;`cpptlm-simmodule-exposed-port-wiring` + `cpptlm-cep-mesh-interconnect-submodule` 于 2026-11-16 **归档** ⇒ slot 已释放,per 台账 Entry #451;此前二者于 2026-11-16 **立项** ⇒ 各占 1 slot,per 台账 Entry #450;此前 `cpptlm-cep-mesh-e2e-carrier` 于 2026-11-16 **归档** ⇒ slot 已释放,per 台账 Entry #449;此前该 change 于 2026-11-16 **立项**并占 1 slot,per 台账 Entry #448;此前 `cpptlm-spec-purpose-batch3` 于 2026-11-16 **归档** ⇒ slot 已释放,per 台账 Entry #445;此前 `cpptlm-spec-purpose-batch1` 于 2026-11-15 **归档** ⇒ slot 已释放,per 台账 Entry #442;此前 `cpptlm-spec-scenario-level-fix` 于 2026-11-15 **归档** ⇒ slot 已释放,per 台账 Entry #439;此前 
`cep-responder-bitmap-expansion` 于 2026-11-14 **归档** ⇒ slot 已释放,per 台账 Entry #424）（档 2 `cep-evidence-tier2-minimal-slice` 于 2026-11-14 **归档** ⇒ slot 已释放,per 台账 Entry #412; `cep-evidence-tier2-minimal-slice` 于 2026-11-13 **立项** ⇒ 占 1 slot,per 台账 Entry #410;C8 `cep-evidence-tier-declaration` 于 2026-11-13 **归档** ⇒ slot 已释放,per 台账 Entry #405;C7 `cpptlm-cep-full-green-run-evidence` 于 2026-11-13 **归档** ⇒ slot 已释放,per 台账 Entry #398;C6 `cpptlm-cep-b3b2-archive-form` 于 2026-11-13 归档 ⇒ slot 已释放,per 台账 Entry #386;C5 `cpptlm-cep-iag-gate-execution-arm` 于 2026-11-12 归档 ⇒ slot 已释放,per 台账 Entry #381;C4 `cpptlm-cep-dod-reading-consistency` 于 2026-11-12 归档 ⇒ slot 已释放,per 台账 Entry #375;`cpptlm-cep-invariant-gate-teeth`(C3)于 2026-11-12 归档 ⇒ slot 已释放,per 台账 Entry #367;`cpptlm-cep-transport-vc-consistency`(C2)于 2026-11-12 归档 ⇒ slot 已释放,per 台账 Entry #354（`cpptlm-cep-transport-vc-consistency`(C2 传输层 VC 
语义一致性判据落地)于 2026-11-12 立项 ⇒ 占 1 个 slot,per 台账 Entry #345;此前 `cpptlm-cep-bridge-reattach-guard`(R-3 装配路径关口)已归档 ⇒ slot 已释放,per 台账 Entry #320;**活口径**:逐次 KPI 变更的**归档流水**见 objective `obj-cep-platform.md` §11 台账(Entry #28 ~ #311 的 KPI 条目)⇒ **本行不堆历史快照**;⚠️ `docs_sync_check` 的KPI 断言只抓「当前/现行/真实」限定的当前态 ⇒ 历史叙述不影响校验）**单一时钟真源**: `ADR-CEP-00 §2 Decision 3`(per oracle v0.4 路线图评审 B1 修订)

<!-- AUTO-SPRINT-START -->
## Current Sprint: sprint-2026-12

| Project | Phase | Priority | Feedback | Proposal |
|---------|-------|----------|----------|----------|
| Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台 | phase-10 | P2 | none | cep-litmus-falsifier-naming-disambiguation |
| Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台 | phase-10 | P1 | none | cep-ssp-config-surface |
| Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台 | phase-10 | P1 | none | cep-ssp-cp-q1b-landing |
| Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台 | phase-10 | P1 | none | cep-ssp-e2e-demo |
| Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台 | phase-10 | P1 | none | cep-ssp-l3-judgeability |
| Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台 | phase-10 | P1 | none | cep-ssp-l3-wiring |
| 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成 | phase-1 | P1 | none | cpptlm-tlm-unit-json-assembly |
| 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成 | phase-1 | P1 | none | cpptlm-tlm-unit-kernel |
| 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成 | phase-1 | P1 | none | cpptlm-tlm-unit-poc |
| 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成 | phase-1 | P0 | none | cpptlm-tlm-unit-subtopology |

### Unmapped (76)
- cep-archforge-ci-failclosed
- cep-b4-evidence-device
- cep-d1-archive-verify-backfill
- cep-doc-hygiene-kpi-and-impl-state
- cep-evidence-tier-declaration
- cep-evidence-tier2-minimal-slice
- cep-fence-consistency-effect-derivation
- cep-freeze-lexicon-pointers
- cep-hop-timing-capability-declaration
- cep-invariant-modeling-batch1
- ... and 66 more

<!-- AUTO-SPRINT-END -->
