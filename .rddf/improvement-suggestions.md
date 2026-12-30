# Improvement Suggestions

> 索引由 `add-improve` 维护；每条指向 `.rddf/improvements/<name>.md`。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-cep-basis-source-kind-and-cell-free](improvements/cpptlm-cep-basis-source-kind-and-cell-free.md) | P1 | 台账 Entry #249 / #251（D-1 可机器判 + DoD 戊） | 2026-11-06 |
| [cpptlm-cep-stub-cache-chstream-surface](improvements/cpptlm-cep-stub-cache-chstream-surface.md) | P0 | ADR-CEP-19 决策 9（显式延期→实施态）/ 台账 Entry #291~#296 | 2026-11-08 |
| [cpptlm-cep-bidirectional-multiport-inbound](improvements/cpptlm-cep-bidirectional-multiport-inbound.md) | P0 | 台账 Entry #310(R-5/R-6 残余)+ #317(全量盘点 · P1 实施轨最高价值) | 2026-11-09 |
| [cpptlm-cep-gate-strength-tooling](improvements/cpptlm-cep-gate-strength-tooling.md) | P1 | 台账 Entry #340 §13.2（C1）+ Entry #341 之后立项；oracle 审查 1 轮（需改后批准,5 MUST 全落）；来源 = `docs/guide/cep-usage.md` §12.8 未结义务清单 R-a / R-e / R-f / R-g / R-h | 2026-11-12 |
| [cpptlm-cep-invariant-gate-teeth](improvements/cpptlm-cep-invariant-gate-teeth.md) | P1 | 台账 Entry #359（D-1~D-5）+ Entry #361（D-6~D-9 + C3a/C3b 切片）；来源 = architect 三次报告 §五 4 处裁决 + oracle 1 轮判定；metis 1 轮 12 条已落盘 | 2026-11-12 |
| [cpptlm-cep-dod-reading-consistency](improvements/cpptlm-cep-dod-reading-consistency.md) | P1 | 台账 Entry #340 的 C4 行（范围纪律：只做 MUST-FIX-1/2）+ Entry #332 ⑧ + Entry #359 ⑤ 四行判据；来源 = architect 二次报告 §六 Q3（锚点重定位，planner 域答复）；metis 1 轮 P0×4 / P1×4 / P2×3 全部落盘 | 2026-11-12 |

## 2026-11-20 · CEP 平台剩余任务规划批次（10 份）

> **来源**：登记册 `.rddf/roadmap/objectives/obj-cep-platform-remaining.md` §6（CEP 缺口清单 v4 + 三队列计划）。
> **审查轨迹**：metis 1 轮（gap 分析）+ oracle 1 轮 + critic 3 轮 → §6 收敛；随后 **metis 1 轮 + critic 1 轮**对用户拍板传播后的修订面复审（两轮均判 REJECT ⇒ findings 已逐条闭合）。
> **登记说明**：本节由用户 2026-11-20 放行登记（`add-improve` 索引由 skill 维护，本节为**批量补登**）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cep-d1-archive-verify-backfill](improvements/cep-d1-archive-verify-backfill.md) | **P0** | 登记册 §1.1 D-1 / §6.2 S3-5；user 拍板 Q-8（分层处置）+ Q-13（统一覆盖，闸不按 `cep` 前缀特判）⇒ **乙层 8 份追溯补验 + 新闸 `archive_verify_check.sh`** | 2026-11-20 |
| [cep-stage-gate-p5-hardening](improvements/cep-stage-gate-p5-hardening.md) | P1 | 登记册 §6.2 S3-11 / 队列 2 **I-0**；architect Q-6a 裁决（P-5 判据形态 = **措辞锚定 + 命中数计数**，⛔ 不用行号）+ Q-6b/c/d（登记面收敛 / TODO 行规则 / 闸头转指）⇒ **顺序机关落地 + P-5 判据修正** | 2026-11-20 |
| [cep-invariant-modeling-batch1](improvements/cep-invariant-modeling-batch1.md) | P1 | 登记册 §6.2 S1-1 批 1；architect Q-4（3 条 invariant 判据形态，载体 = 裁决记录 §2.4）+ M-1 + C-1 + C-2 + Q-5（13 键 golden）⇒ **3 条处置落地**（⛔ 非「3 条建模」）| 2026-11-20 |
| [cep-invariant-modeling-batch2](improvements/cep-invariant-modeling-batch2.md) | P2 | 登记册 §6.2 S1-1 批 2；architect Q-4（schema 13→14 形态）+ 队列 2 **I-6a**（litmus change）⇒ **⏳ 阻塞**：user ratify 未落 | 2026-11-20 |
| [cep-tier2-second-family-tilelink](improvements/cep-tier2-second-family-tilelink.md) | P1 | ⛔ **⏸ 已拆分 · 不可开工**(2026-11-21 architect 裁决:engine 侧观测落点路径与 TLE-05 冲突 ⇒ 目标由 **I-7a**(`TreeManager::view_of`)+ **I-7b**(`cep-tilelink-home-side-state-driver`)承接)｜原登记:登记册 §6.2 S1-2；队列 2 **I-7**；⇒ **⛔ BLOCKED**：`TreeManager` 无 `view_of`（仅 `lookup`，有副作用）⇒ 须 architect 裁 Q-a | 2026-11-20 |
| [cep-doc-hygiene-kpi-and-impl-state](improvements/cep-doc-hygiene-kpi-and-impl-state.md) | P2 | 登记册 §6.2 S2-6 / S3-6 / S3-7 / S3-8（A 类 2 项）+ 队列 2 I-1 / I-2 / I-3 | 2026-11-20 |
| [cep-registry-stale-cleanup](improvements/cep-registry-stale-cleanup.md) | P1 | 登记册 §6.2 S2-6b/d / S3-1 / S3-2 / S3-9；architect Q-7（5 处 canonical = 台账 §11）+ Q-6e（R 编号空间冻结）⇒ **登记面收敛** | 2026-11-20 |
| [cep-spec-stale-refs-r14-r15-r20](improvements/cep-spec-stale-refs-r14-r15-r20.md) | P2 | 登记册 §6.2 S3-8（B 类 **5** 项）；user Q-9（B → openspec change）+ 裁决记录 §10.9.3（R-12 / R-13 由 A 类改归 B 类）⇒ **走 openspec change**（占 1 KPI slot）| 2026-11-20 |
| [cep-archforge-ci-failclosed](improvements/cep-archforge-ci-failclosed.md) | P2 | 登记册 §6.2 S2-8；user Q-10 拍板**方案甲**（缺席打 `[SKIP]` + CMake `SKIP_REGULAR_EXPRESSION` ⇒ ctest 记 **Skipped 而非 Passed**）⇒ 队列 2 **I-9** | 2026-11-20 |
| [cep-openspec-version-pinning](improvements/cep-openspec-version-pinning.md) | P3 | 登记册 §6.2 S3-4；队列 2 **I-8**（`openspec` 版本未 pinning ⇒ 版本漂移不可察）| 2026-11-20 |

## 2026-11-21 · I-6 / I-7 架构裁决后的两份 backlog（2 份）

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cep-memory-model-operational-trace](improvements/cep-memory-model-operational-trace.md) | P2 | architect 裁决记录 `.rddf/reviews/cep-invariant-batch2-adjudication-2026-11-21.md` §三（登记册 §6.4 队列 2 的 **I-6 决策 2**：本仓**不定义** `rfe/fr/ws` 语义 ⇒ 独立立项）| 2026-11-21 |
| [cep-tilelink-tree-manager-view-of](improvements/cep-tilelink-tree-manager-view-of.md) | P2 | architect 裁决记录同文件 §四（登记册 §6.4 队列 2 的 **I-7 决策 3** = I-7 拆 a/b；本单元 = **I-7a** = `TreeManager::view_of` const 纯查询；⚠️ 旧单元 `cep-tier2-second-family-tilelink` 的 engine 侧观测落点路径与 TLE-05 冲突 ⇒ 已标 ⏸ 不可开工）| 2026-11-21 |
| [cep-tilelink-home-side-state-driver](improvements/cep-tilelink-home-side-state-driver.md) | P2 | architect 裁决记录同文件 §四（登记册 §6.4 队列 2 的 **I-7 决策 3** = I-7 拆 a/b；本单元 = **I-7b**；前置 = **I-7a** `TreeManager::view_of`）| 2026-11-21 |

## 2026-11-23 · Gen 族 Gap 闭合批次（2 份）

> **来源**：`.rddf/roadmap/cep-gen-family-gap-closure.md`（本轮实施路径文档 · Oswald 博士论文 178 页一手 PDF 逐章核对 × 本仓 CEP 实现面对照）。
> **用户裁决**：2026-11-23 批准「I1 完整闭环 + I2 登记」。
> **审查轨迹**：metis 各 1 轮（I1 处置 17 条 / I2 处置 3 条，见各单元 `## 审查轨迹`）。
> **实施状态**：I1 = 已实施并归档（builder · 2026-11-23）· I2 = ✅ **本轮实施阶段 1**并归档（builder · 2026-11-23；阶段 1 零冻结面 + 零 main spec delta ⇒ `skip_specs: true`；验收 PASS（无条件）· 归档 `2026-11-23-cep-litmus-falsifier-naming-disambiguation`；⚠️ **阶段 2**（实际改名 + 冻结面 spec REMOVED requirement）另立）。
> **登记说明**：本节由 builder 补登（planner 角色写集不含本文件 ⇒ 当时被 role-gate 拦；builder 写集为 `**`）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cep-protocol-engine-capability-declaration](improvements/cep-protocol-engine-capability-declaration.md) | P1 | gap 分析 G1（协议 FSM 承载能力无机器可查的现状面）；来源 = `.rddf/roadmap/cep-gen-family-gap-closure.md` §2.2 F1/F2/F3 + §2.3 G1；先例 = `MesifProtocolEngine::kEngineDecisions[]` | 2026-11-23 |
| [cep-litmus-falsifier-naming-disambiguation](improvements/cep-litmus-falsifier-naming-disambiguation.md) | P2 | gap 分析 G6（「litmus」命名与能力错配）；来源 = 同文件 §2.3 G6；✅ **已实施阶段 1 并归档**（零冻结面 · 零 main spec delta · `skip_specs: true`；⏸ 阶段 2 另立） | 2026-11-23 |

## 2026-11-25 · ADR-CEP-22 SU ⑥ 的 L2 承接（1 份）

> **来源**：`ADR-CEP-22` SU(2026-11-25) ⑥ 的 **L2** 行（「v1 的迹为手写 ⇒ 判定与仿真无关 ⇒ **另立 backlog**」）。
> **缺口实测**：该「另立」从未执行 —— `.rddf/improvements/`（建条目前 **73** 份）无此条 · 本索引无相关行 · 台账 §11 仅 4 处散文边界声明（`:28661` / `:29037` / `:29084` / `:29155`）。
> **性质**：`🟢 已登记·backlog` · ⛔ **未立项 ⇒ 不占 KPI slot** · ⛔ **只登记，不实施**（开工前须先过架构裁决 —— 见条目 What Changes ⑥ 的立项门）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cep-memory-model-runtime-trace](improvements/cep-memory-model-runtime-trace.md) | P2 | `ADR-CEP-22` SU(2026-11-25) ⑥ 的 **L2** 行 | 2026-11-25 |
| [cep-ssp-cp-q1b-landing](improvements/cep-ssp-cp-q1b-landing.md) | P1 | `CP-Q-1b` 裁决（已 ratify R1~R4）+ 3 份 ADR SU | 2026-11-26 |
| [cep-ssp-batch2](improvements/cep-ssp-batch2.md) | P1 | 批 1 的 `cep-ssp-declaration.md:57`（⑦⑧⑨⑩）+ `ADR-CEP-24` 决策 6 | 2026-11-26 |
| [cep-ssp-config-surface](improvements/cep-ssp-config-surface.md) | P1 | objective `obj-cep-ssp-driven-pipeline` §4.3（SYN-1）· architect 裁决 `SYN-D1`（v2）· metis 1 轮 | 2026-11-28 |
| [cep-ssp-e2e-demo](improvements/cep-ssp-e2e-demo.md) | P1 | objective `obj-cep-ssp-driven-pipeline` §4.4（SYN-3）· 用户 3 项裁决（2026-11-29）· metis 1 轮 15 条 | 2026-11-29 |
| [cep-ssp-l3-wiring](improvements/cep-ssp-l3-wiring.md) | P1 | objective `obj-cep-ssp-driven-pipeline` §4.5（SYN-4 · 前置 3）· 用户 2 项裁决（2026-11-30：F6 作用域 (b) + 形态 = `SspDrivenProtocolEngine` 自身）· metis 1 轮 16 条（⇒ **拆 S1/S2**：本单元 = S1 机制侧 · **零冻结面**；S2 = `cep-ssp-l3-judgeability` 待立项）| 2026-11-30 |

## 2026-12-01 · TLMModule Legacy 清理（1 份）

> **来源**：用户计划 `.rddf/plans/20261201-tlm-module-legacy-cleanup.md` + 决策源 `docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md`（Proposed · oracle 1 轮 + critic 1 轮，0 BLOCKER）。
> **性质**：`🟢 已起草` · 框架层清理（`include/core`）· 与 `TlmUnit` 体系删除独立、目标承接、逐步清退（原 BlueModule 计划已作废）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-module-legacy-cleanup](improvements/cpptlm-tlm-module-legacy-cleanup.md) | P1 | 用户计划 + `ADR-X.19`（Proposed） | 2026-12-01 |

## 2026-12-02 · TlmUnit 事务层内核 Phase 1（1 份）

> **来源**：决策源 `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（Proposed · oracle 咨询 1 + 评审 1 REJECT→修订→闭合 APPROVE + critic 1 REJECT→修订→复审 APPROVE_WITH_CONDITIONS · 0 BLOCKER）· 取代 BlueModule 计划（`ADR-X.18` 未签发）。
> **性质**：🟢 已起草 · 框架层事务边界（`include/core` + `include/ext`）· **范围 = ADR-X.20 Phase 1（PoC）** = 容器统一 + Packet-only 边界。
> ⚠️ **范围纪律**：ADR 的 V-4~V-13（账本聚合 / 拆分重组 / `TxnBoundary` / 时间层 tiebreak / 冻结放开 / 容器迁移）**全部后置**为独立 change —— 逐条归属见 improvement 的「范围 · Out of Scope」。
> ⚠️ **metis 1 轮 18 条逐条处置**：其中 P0×6 指出初稿**多处判据恒真/恒绿/不可达**（`git diff` 无基线 ⇒ 提交后恒绿；「两个 TU 同名注册返回同一 id」在静态库下恒真；「ChStream 叶子不带 `TxnIdExt`」不是可制造状态）⇒ 已全部核实并修订（判据口径：存在性只作辅助 + git diff 必钉基线 + 禁恒真判据）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-kernel](improvements/cpptlm-tlm-unit-kernel.md) | P1 | `ADR-X.20`（Proposed）· 取代 BlueModule 计划 · metis 1 轮 18 条 | 2026-12-02 |

## 2026-12-04 · TlmUnit 拓扑级 PoC 验证（1 份）

> **来源**：决策源 `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（**Proposed** · oracle 2 轮 + critic 1 轮 · 0 BLOCKER）· 判据真源 `docs/architecture/17-tlm-unit-poc-verification.md` v0.3 §6（**45 条 P 判据**，⛔ 不重新发明）· 载体 `docs/architecture/15-tlm-unit-architecture.md` §7 **P1.5 行**。
> **性质**：🟢 已起草 · 框架层拓扑取证（`include/core/tlm_unit_codec.hh` 改 + `include/poc/` + `src/poc/` **独立 target `cpptlm_poc`** + 2 个测试文件）· **零生产污染**。
> ⚠️ **范围纪律**：`ADR-X.21` **D2**（`TlmUnitPacketPort` / `ModuleFactory` 装配 / `classify_endpoint` 守卫）**不在本 change 内**（装配面独立 change）⇒ 本 change **手工接线**真实端口对象但**不建装配语义**（doc17 §9 R4）；⛔ 不做时间层（P4）· ⛔ 不删任何既有测试文件 · ⛔ 不改 `TxnBlock` 字段集 / Bundle 结构体 / 4 个冻结头。
> ⚠️ **三条实施期硬约束已写入 AC**：① `ADR-X.18` **D2 与 D3b 必须同批**（只上 D2 ⇒ 响应继承 `PKT_REQ` ⇒ 合法响应全被误拒）；② **通道腿选择 SHALL 回声驱动**（⛔ 禁 recency；双通道 awaiting 且 `handle == 0` ⇒ 歧义抛）；③ **P-4.5 显式二选一 = PoC 本地接线守卫**（⛔ 不改核心 `PortPair`；⚠️ 登记与 gem5 `OverwriteConnection` 的有意分歧）。
> ⚠️ **红绿分离**：照抄 CEP 先例修订② —— 「判定结论为红」ctest **仍绿**且结论登记为交付物；**仅**「判据实现退化」才红。⇒ 不分会级联阻塞 KPI slot。
> ⚠️ **⛔ 零固化计数**（`[tlm_unit]` 断言数随提交漂移 ⇒ 一律用命令取数）· ⚠️ **测试命名一律 `tlm_unit_poc*` 前缀**（⛔ 不用 `poc_*`）。
> ⚠️ **metis 1 轮处置**：逐条见 improvement 的「## metis 结论」段。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-poc](improvements/cpptlm-tlm-unit-poc.md) | P1 | `ADR-X.18`（Proposed）+ doc17 §6 的 45 条 P 判据 · metis 1 轮已处置 | 2026-12-04 |

## 2026-12-04 · TlmUnit 装配面批次（2 份）

> **来源**：`ADR-X.21`（Proposed，`TlmUnit` 外部 Packet 平面）+ `ADR-X.22`（Proposed，Parent = X.21；oracle 2 轮 + critic 2 轮 · 最终 PASS / mergeable yes / scope_exceeded false）。
> **顺序（user 拍板 2026-12-04）**：`subtopology`（P0）先落地 ⇒ `json-assembly`（P1）才可开工 —— 后者的 V22-1/V22-2/V22-3/V22-12 以 `TlmUnitPacketPort` 为前提。
> **审查轨迹**：ADR 层已完成 oracle + critic（⛔ 不在 improvement 层重复）；improvement 层的 metis 1 轮覆盖两份，逐份清单见各自「## metis 结论」段。
> **范围纪律**：`subtopology` ⛔ 不含 JSON 装配面；`json-assembly` ⛔ 不含 Packet 平面本体与跨层环检测。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-subtopology](improvements/cpptlm-tlm-unit-subtopology.md) | **P0** | `ADR-X.21`（Proposed）+ 其 2026-12-04 SU 环检测义务 · 范围 = D1~D8 + D7b + 层数上限 | 2026-12-04 |
| [cpptlm-tlm-unit-json-assembly](improvements/cpptlm-tlm-unit-json-assembly.md) | P1 · 🟢 **可立项**（2026-12-07 解阻：subtopology 已归档） | `ADR-X.22`（Proposed，Parent X.21）· 前置 = subtopology（✅ 已归档）· ⚠️ 与 C2 同改 `classify_endpoint` ⇒ **串行，C2 先** | 2026-12-04 |

## 2026-12-07 · 装配面硬化批次（2 份）

> **来源**：`ADR-X.23`（Proposed · oracle 2 轮（REJECT→APPROVE）+ critic 1 轮（APPROVE_WITH_CONDITIONS · mergeable yes · 0 BLOCKER）· 审稿报告 `.rddf/reviews/ADR-X.23.md`）+ `ADR-X.22`/`ADR-X.18`/`ADR-X.21` 的 2026-12-07 `## Status Update`。
> **顺序（user 拍板 2026-12-07）**：`port-manager-ownership-lifetime`（P0）先落地 ⇒ `directional-cycle-detection`（P1）后开工 —— 后者的正例走**工厂路径**，与前者文件面几乎不交（可独立 revert）；且前者落地后端口释放时机提前 ⇒ 后者的方向属性读取点必须**全在装配期**（跨 change 断言写在 C2 的 Impact 段）。
> **审查轨迹**：ADR 层已完成 oracle + critic（⛔ 不在 improvement 层重复）；improvement 层的 metis 1 轮覆盖两份，逐份清单见各自「## metis 结论」段（**user 已裁决 2 项**：① C1 的 CI 绿门按**窄声明**（`tlm_unit_kernel` 条目转绿 + 全量泄漏普查工件），⛔ 不承诺「全量 0 泄漏」② 两份**改名**，去掉与 `ADR-X.19` 撞名且与事实相反的 `legacy`）。
> **范围纪律**：`port-manager-ownership-lifetime` ⛔ 不含 F-14（`EventQueue`/`TickEvent`，已具名 backlog）/ F-17（VC 残留 `Packet*`）/ F-18（测试侧裸 `new PortPair`）/ F-20（测试侧 `heap-buffer-overflow`，不进 CI）/ F-12 / F-19；`directional-cycle-detection` ⛔ 不含跨层环检测 / `on_assembled()` 代码级转发 / JSON 连接字段 / 精确判环，⛔ **不得**挂 `cpptlm-tlm-unit-json-assembly`（其范围纪律显式排除 Packet 平面本体与 per-layer 环检测，而前置 `subtopology` 已归档 ⇒ 该义务当前无活载体）。
> **已具名 backlog（2026-12-07 · 仅登记名字，暂不建独立 improvement 文件）**：`cpptlm-eventqueue-tickevent-ownership`（F-14 `EventQueue` 不 delete `TickEvent`）· `cpptlm-vc-buffer-packet-ownership`（F-17 VC 队列残留 `Packet*`）· `cpptlm-test-portpair-raw-new-cleanup`（F-18 测试侧裸 `new PortPair`）· `cpptlm-vram-test-backing-injection`（F-20 测试侧 `heap-buffer-overflow`，不进 CI）。
> **已起草（2026-12-08 · planner）**：`cpptlm-step6-portpair-double-bind-guard`（B-9 · Step 6 通用路径加**两端** `isBound()` 守卫）⇒ `.rddf/improvements/cpptlm-step6-portpair-double-bind-guard.md`（11 条 AC · metis 1 轮已回填）。⚠️ 前置非零：改写 `configs/wildcard_patterns.json` 的 1 src → N dst（**保留 `group:`**；⛔ 不可用 `shared_l1.0` —— Step 6 早于 Step 7a mirror ⇒ silent drop）+ 处置 `configs/example_emitter_soc.json`（第二双绑现场）+ 同步 `test_load_new_configs.cc`；⚠️ 若 `json-assembly` 草稿 D3b 先落地 ⇒ B-9 关闭、不另立；**Step 7b ChStream 二次绑定**为**独立同型缺口**（objective §5 row 7），⛔ 不并入 B-9。
> **已起草（2026-12-09 · planner）**：3 个 ADR SU `owner=` 派生载体（A 阶段收口的跨角色登记）：
> - [`cpptlm-tlm-unit-ppr18-two-bucket-cycle-report`](improvements/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report.md) —— PPR-18「两方向子图各含一环 ⇒ 分别报出」（`ADR-X.22` 2026-12-09 SU · 7 条 AC · 固定 Request→Response 顺序各取一 witness + 改写 DC-B9 tripwire）· ✅ **已批准（2026-12-15 user）**。
> - [`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip`](improvements/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip.md) —— D-7 解冻 `pcie_endpoint_ip.hh`（`ADR-X.20` V-10 子项 B · 8 条 AC · 含 5 条 bogus 路径修正 + A-13 同批移除 + 替代判据）· ✅ **已批准（2026-12-15 user）**；⚠️ 硬前置 = **AC-6 两份文档 amendment**（`ADR-X.22` V22-20 路径集 5→4 由 architect 追加 SU · json-assembly AC-12 5→4 由 planner 改），⛔ 与 C 无强制序（原「C 先归档」一说已按 metis N4 废止）。
> - **V-14 仓级关闭条件** ⇒ **追加**到既有 [`cpptlm-tlm-module-legacy-cleanup`](improvements/cpptlm-tlm-module-legacy-cleanup.md)（⛔ 不新建重复议题；关闭动作 = 本 change 归档后 architect 追加 `ADR-X.20` SU）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-port-manager-ownership-lifetime](improvements/cpptlm-port-manager-ownership-lifetime.md) | **P0** · ✅ **已归档**（2026-12-07） | `ADR-X.23`（Proposed · 0 BLOCKER）· 范围 = D1~D8 + V23-1~V23-9 判据（+ metis 增补 9 条决定性 AC）· CI 绿门按**窄声明** | 2026-12-07 |
| [cpptlm-tlm-unit-directional-cycle-detection](improvements/cpptlm-tlm-unit-directional-cycle-detection.md) | P1 · ✅ **已归档**（2026-12-08） | `ADR-X.22` 2026-12-07 SU（方向维度）· 范围 = V22-19 + V22-19b 展开为 15 条 AC（+ delta spec MODIFIED）· 前置 = 上一行 | 2026-12-07 |

## 2026-12-10 · ADR-X.22 转 Accepted 收口批次（1 份）

> **来源**：`ADR-X.22` 2026-12-10 `## Status Update`（V22-18/V22-21 作用域口径澄清）+ `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（architect 的 V22 逐条证据审计）。
> **性质**：把 `ADR-X.22 → Accepted` 的两类**跨角色前置**合并为一个 closeout change —— ① main spec 正文 `## MODIFIED` × 2（`tlm-unit-cross-layer-name-uniqueness` `:181` 全称 SHALL → 点用点；`tlm-unit-leaf-adapter-registration` `:160` → 直接装配的本层）② V22-7 / V22-14 正向 补测 ③ improvement AC-11 澄清块 + suggestions 登记。
> **审查轨迹**：ADR 层已完成 oracle（REJECT→精确化）+ critic（APPROVE_WITH_CONDITIONS · mergeable yes）；本 improvement 层 metis 1 轮（20 条 findings）已回填见其 `## metis 结论` 段。⚠️ 立项前须先完成该 improvement 的 §立项前 spike 两项（`instantiateAll` 重入 / V22-14 ≥2 层拓扑可达性）。
> **边界**：⛔ 不改实现逻辑 / 不改 `ADR-X.22` 正文·判据·Status（architect 归档后回填 + 判 Accepted）/ ⛔ 不动 F-14 全量。
> **实施状态（2026-12-10 · builder）**：`cpptlm-tlm-unit-assembly-v22-closeout` **已归档**（`openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-assembly-v22-closeout/`）· 7/7 task · delta 已合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md`（`~ 2 modified`，其余 10 个 requirement 逐字未动）· verifier verdict cache **6 pass + AC-2 partial**（AC-2 为 post-archive 判据 ⇒ `verification_state=passed`）· critic 轮 1 `APPROVE_WITH_CONDITIONS`（mergeable yes / 0 BLOCKER / 6 SHOULD_FIX 全处置，见 `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-arch-review.md`）· 交接包 `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md`（V22-7/10/14/18/21 逐条证据 + mutation 记录）。
> **⚠️ 交 planner（builder 不手改 objective）**：`.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` §5 **row 12** 状态仍为「🟢 可立项」⇒ 实际已归档；§12 状态更新协议规定该文件**唯一写入方 = `rdd-planner`** ⇒ builder **未改**（曾改后按 §12 撤回）⇒ ✅ **已于 2026-12-11 由 planner 更正**：row 12 → 「✅ 已归档（2026-12-10）」+ §11 已追加 sprint-review 行（本行保留 2026-12-10 的交接原文，不改写历史表述）。
> **⚠️ 交 architect（ADR 回填前置）**：V22-10 等价性裁定待确认；V22-21 按「**R7 部分闭合**」口径回填（同一子树根下同名兄弟不算歧义 ⇒ 归 F-14）；V22-18 / V22-21 待 main spec 正文合并后（**已合并**）即可勾选。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-assembly-v22-closeout](improvements/cpptlm-tlm-unit-assembly-v22-closeout.md) | P1 · ✅ **已归档**（2026-12-10 · 7/7 task · verifier 6 pass + AC-2 partial ⇒ `verification_state=passed` · critic 轮 1 `APPROVE_WITH_CONDITIONS` / 0 BLOCKER · 归档件 `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-assembly-v22-closeout/`） | `ADR-X.22` 2026-12-10 SU + `.rddf/reviews/ADR-X.22-V22-evidence-audit.md` · 前置 = json-assembly 已归档 | 2026-12-10 |

## 2026-12-11 · ADR-X.22 剩余门槛收口批次（3 份）

> **来源**：`ADR-X.22` 2026-12-11 `## Status Update`（V22 判据回填 21/24 · 3 条未勾的具名理由 + 16 项交办登记）+ critic 轮 1/2（`REJECT` → `APPROVE_WITH_CONDITIONS` / 0 BLOCKER）+ oracle 裁定复核（`REJECT` ⇒ architect 方案撤回重做）。
> **性质**：把 `ADR-X.22` 转 `Accepted` 的剩余门槛拆成**三块**（按**可写性/前置依赖**拆，不按优先级拆）：① 候选集契约语义（等 architect SU）② 纯取证（零依赖可立即开工）③ 治理与授权（ADR 放行关键路径）。
> **审查轨迹**：本批 3 份经 **metis 1 轮**（覆盖 3 份，两次会话合并共 21 findings）⇒ **全部采纳并逐条回填**（各份 `## metis 结论` 节留痕）。⚠️ metis 审出并已修正的事实错误：V22-23 **已是 `[x]`**（真实未勾 = V22-2 / V22-10 / V22-21）⇒ 「21/24 → 24/24」不成立（真实上限 **23/24**）；且**候选集存在三处互斥口径**（main spec `:195` 含模块实例名 / closeout improvement `:79` 仅对象·叶名 / `ADR-X.22:344` 全集）⇒ ① 的第一顺位产物改为**三口径裁定**。
> **建议执行序**：②（零依赖，可立即开工）→ **architect 的候选集 SU**（① 的前置）→ ① → ③ 的 AC-1 / AC-4。
> **change 数量预算**：本批 3 份合计 **Proposed change ≤ 3**（KPI：`AGENTS.md`「Proposed ≤3」）⇒ ① 的 delta 草案**只出交接包文本片段**、⛔ 不在 `openspec/changes/` 下建空 change 占 slot。
> **本批 planner 已直接完成（非 improvement 的 AC）**：objective §5 **row 12 → 「✅ 已归档（2026-12-10）」** + §11 sprint-review 行（§12 唯一写入方 = planner）；`.rddf/improvement-suggestions.md:141` 的过期断言（「row 12 仍为 🟢 可立项…请 planner 改」）已追加事实更正（保留 2026-12-10 的交接原文，不改写历史表述）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-b7-ambiguity-candidate-set](improvements/cpptlm-tlm-unit-b7-ambiguity-candidate-set.md) | P1 · ✅ **已完成 · 已闭合**（决策包 · AC-2 三方映射表 + AC-3 变异/差集/配置面补测 + AC-5 交接片段 352 字符 + AC-7 落序与闸判据 + AC-9 交接包 ⇒ **AC-1~AC-9 全闭合**；⚠️ 非实施 change、不占 Proposed slot；G1~G3 常驻闸已落测（2026-12-18 · `scripts/test/spec_su_anchor_check.sh` + ctest `spec_su_anchor_check`）） | `ADR-X.22` 2026-12-11 SU（B-7 候选集 + main spec 假契约 + F-14 指针）· 三口径裁定为第一顺位产物 | 2026-12-11 |
| [cpptlm-tlm-unit-v22-evidence-backfill](improvements/cpptlm-tlm-unit-v22-evidence-backfill.md) | P1 · ✅ **已批准**（2026-12-11 user 批准）· ✅ **已归档**（change `cpptlm-tlm-unit-v22-evidence-backfill`，2026-12-11；验收 10/10 PASS） | `ADR-X.22` 2026-12-11 SU（V22-2 / V22-10 取证缺口 + V22-23 变异载体缺失）+ critic 轮 1 BLOCKER B1 | 2026-12-11 |
| [cpptlm-tlm-unit-v22-residual-governance](improvements/cpptlm-tlm-unit-v22-residual-governance.md) | P1 · ✅ **已完成 · 已闭合**（治理面 · AC-1~AC-9 全闭：AC-2/7/9 由 2026-12-13 交接包交付 · **AC-5 由 2026-12-18 change `cpptlm-tlm-unit-assembly-surface-purpose-fix` 闭合** —— `## Purpose` 占位改实质 Purpose ⇒ spec strict valid） | `ADR-X.22` 2026-12-11 SU（无活载体风险 + AC-2 判据形式）+ critic 轮 1/2 的 SF-1/SF-2/SF-5/NIT-3 + metis 1 轮（21 findings） | 2026-12-11 |
| [cpptlm-tlm-unit-b7-ambiguity-implementation](improvements/cpptlm-tlm-unit-b7-ambiguity-implementation.md) | P1 · ✅ **已实现并归档**（change `cpptlm-tlm-unit-b7-ambiguity-implementation`，2026-12-13 归档；`[b7-ambiguity]` **12 例** + 三变异逐条吻合 + 回归差集 **0**（前 255 / 后 259）+ witness 四选一 = **`no-op`** · 验收 11 AC：10 pass / 1 partial（AC-7 已由 architect 计数更正闭合）/ 0 fail · ⛔ delta 落序守卫（`ADR-X.22:348`）已满足 · 📌 **P1 计数口径已闭合（2026-12-13）**：命令 `grep -l '"group:' configs/*.json examples/**/*.json` ⇒ **7 份**；**可独立运行 6 份**（A 跑 5 + 本轮补 `soc_cluster_a.json`）；`configs/base.json` = 模板片段（`common/modules.json` **存在**，但只定义 `l1_template` 而 base 引用未定义的 `l1`）⇒ `rc=139`，且 **Oct-08 基线同样 rc=139** ⇒ pre-existing，⛔ 原记「缺 include 文件」的论据有误） | `ADR-X.22` 2026-12-11 候选集 SU（裁决一~八 + 验收矩阵 T1~T16）· oracle REJECT 12 条 + critic 10 SHOULD_FIX 全吸收 | 2026-12-11 |
| [cpptlm-module-group-instance-registry-fix](improvements/cpptlm-module-group-instance-registry-fix.md) | P1 · ✅ **已实施**（2026-12-14 planner 同步 · F-14 全量修复载体 · 组表按名覆盖 / 跨装配残留 / 失败清理误摘 + 残余闭合 · 剪枝缺口的**实现**由 A 承接 · 实现由两个**已归档** change 承接：D3 = `cpptlm-module-group-unregister-delete-removal` · D1/D2/D4/D5 = `cpptlm-module-group-instance-registry-fix` · 决策真源 `ADR-X.24`（Proposed）· AC-1~AC-7 实质内容均达成 · ⛔ **未完全闭合**：G-1 交接包载体（✅ 已建 2026-12-14 builder · commit `93cd6fca`）· G-2 change AC 弱化差异 · G-3 `ADR-X.22` 残余回填（✅ 已回填 2026-12-14 architect）· G-4 转 Accepted 待 user 裁决 · G-5 三项 critic backlog（✅ 已裁决 2026-12-14 architect：三项均维持 backlog、均不升为 D2/D4 修订）⇒ 详见 improvement「已知缺口与交办」段） | `ADR-X.22:325`（F-14 全量修复另立载体）+ `:359` ⑥ 具名载体门槛 + ③ 的 AC-4（条件已解除） | 2026-12-11 | `ADR-X.22` 2026-12-11 SU（无活载体风险 + AC-2 判据形式）+ critic SF-1/SF-2/SF-5/NIT-3 | 2026-12-11 |
| [cpptlm-gate-drift-reconcile](improvements/cpptlm-gate-drift-reconcile.md) | P1 · ✅ **已实施**（2026-12-14 builder 实施 + 验收 · 7 闸 → 6 绿 + 1 阻塞 · 台账 Entry **#580** · 验收报告 `.rddf/reviews/cpptlm-gate-drift-reconcile-verify.md` · metis 1 轮已回填（P0 7 / P1 5 / P2 3 + 6 边界）· 7 闸 = **6 绿 + 1 阻塞**：G-E 被 `cep-ssp-l3-judgeability` T5.6/AC-17 阻塞 ⇒ 只登记不修 · ✅ **口径已裁决（2026-12-14 user）**：Q-1 = (b) 窄词法修正 + SELFTEST · Q-2 = (a) `git ls-files` 入库口径 · Q-3 = `rdd-quick`（builder P0 判定）· G-E 阻塞登记（T5.6/AC-17）） | 2026-12-14 实测（仓根）：7 闸 7 红 —— `cep_docs_sync_check` 26 处（**4 个文件**：10/10/3/3）· `cep_registry_baseline_check` 5 项计数（声明在 `obj-cep-platform-remaining.md:22/27/28`；disk 198 / tracked 87 / 日期过滤 63 vs 53）· `archive_verify_check` 2 项缺 `-verify.md` · `cep_doc_ref_check` 1 处（**分支名** `openspec/cep-ssp-l3-wiring` 被路径闸误捕）· `cep_e2e_reconcile_check` 1 orphan（阻塞）· `cep_iag_gate_reconcile_check` C6 12≠13（清单在 `scripts/CMakeLists.txt:78`）· `cep_ssp_declaration` ctest 工作目录缺陷（仓根实跑全绿） | 2026-12-14 |
| [cpptlm-module-group-assembly-failure-rollback](improvements/cpptlm-module-group-assembly-failure-rollback.md) | P1 · ✅ **已实施并归档**（2026-12-14 · 台账 Entry **#582** · 实现 `5630b365` · 归档 `855dd98a` · AC-1~AC-10 全 ✅ · 2 处决定性变异 · 20 例/128 · 回归 `[pcie]` 453/36777 · 承接 S1 裁决「② 改机制」· metis 1 轮已回填（P0 5 / P1 5 / P2 2 + 6 边界）· ✅ **Q-1 已决 = (B) 失败时恢复旧代登记**（`ADR-X.24` SU「S1 收口」条 · oracle APPROVE · critic 0 BLOCKER · 新增判据 `V24-11` ①~⑧）· AC 已按 V24-11 重写 · Q-2 门槛按 ≥2 模块/公共 API/schema（若新增访问器 ⇒ 走 OpenSpec change）· **待 user 批准**） | `ADR-X.24` §Status Update 2026-12-14「G-5 收口」条的 **S1** 行（失败路径下 `getAllInstances()` 与 `registeredInstanceNames()` 不同源 · 可达）⇒ D2 清理点 1 的机制变更 | 2026-12-14 |

## 2026-12-16 · D3-β 前置登记（1 项 · 仅登记未起草）

> **来源**：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 2026-12-16 裁决（D3 拆 D3-α / D3-β）+ `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md`（architect / oracle 复核）。
> **性质**：🟢 **仅登记名**（⛔ 未起草 improvement 文件、不占 Proposed change slot）；前置 = 该子树 P5 叶子壳化完成 + X.18 后续 ADR（多入向 B-5 / 单元自发事务 D7）+ 父链子树同批迁移或过渡态豁免；D3-α 蓝图基座不依赖此项。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| `cpptlm-tlm-unit-followup-inbound-spontaneous-adr`（待起草） | P2 · ⛔ **已过期（2026-12-23 复核）**：前置「X.18 后续 ADR」已由 `ADR-X.25`（Accepted 2026-12-22 · D25-3 多入回程/自发事务 + D25-7 扩展 X.18 B-5/D7；X.18 2026-12-20 SU）完成 ⇒ D3-β 立项条目改由 2026-12-23 节 `cpptlm-tlm-unit-d3-beta-external-plane` 承接 | D3-β 前置 · `ADR-X.18` B-5（多入向转发）/ D7（单元自发事务）后续 ADR | 2026-12-16 |

## 2026-12-16 · D3-α 前置（1 份）

> **来源**：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 2026-12-16 裁决（D3-α 蓝图基座）+ §3.3/§3.8；`.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md`。
> **性质**：🟢 已立项（`openspec/changes/cpptlm-tlm-unit-blueprint-contract-gate/proposal.md` 已起草，待 P0 批准 / builder 实施）；范围 = V16-4 蓝图契约运行时校验 + 蓝图契约 ctest 闸，⛔ 不含 D4/D5/D3-β/P5/P6。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-blueprint-contract-gate](improvements/cpptlm-tlm-unit-blueprint-contract-gate.md) | P1 · ✅ 已实施并归档（2026-12-16 · `2026-12-16-cpptlm-tlm-unit-blueprint-contract-gate`） | doc16 §5 2026-12-16 D3-α 前置 · V16-4 | 2026-12-16 |

## 2026-12-16 · D3-α 其余切片（1 份）

> **来源**：`.rddf/reviews/d3-alpha-container-blueprintization-design-2026-12-16.md`（architect 设计交办）+ doc16 §5 D3-α 裁决。
> **依赖**：`cpptlm-tlm-unit-blueprint-contract-gate`（已完成，V16-4 已勾）。
> **性质**：🟢 已立项（`openspec/changes/cpptlm-tlm-unit-blueprint-base-container-migration/proposal.md` 已起草，待 P0 批准 / builder 实施）；范围 = 蓝图基座 helper + 三入口迁移，行为保持，无 main spec delta。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-blueprint-base-container-migration](improvements/cpptlm-tlm-unit-blueprint-base-container-migration.md) | P1 · ✅ 已实施并归档（2026-12-16 · `2026-12-16-cpptlm-tlm-unit-blueprint-base-container-migration`） | D3-α 其余切片 · architect design handoff | 2026-12-16 |

## 2026-12-17 · D4 实例级端口数（1 份）

> **来源**：doc16 §3.4（D4 / V16-7）+ `.rddf/reviews/d4-instance-port-count-design-2026-12-17.md`（architect 设计交办）。
> **性质**：🟢 已立项（`openspec/changes/cpptlm-tlm-unit-instance-port-count/proposal.md` 已起草，待 P0 批准 / builder 实施）；范围 = `params.port_count` 实例级收缩 + 首期 5 类型 + 越界/不支持类型 fail-loud；⛔ 不含 TlmUnit 外部 Packet 端口 / D5 / D3-β / P5/P6。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-instance-port-count](improvements/cpptlm-tlm-unit-instance-port-count.md) | P1 · ✅ 已实施并归档（2026-12-17 · `2026-12-17-cpptlm-tlm-unit-instance-port-count` · 4/4 AC PASS · doc16 V16-7 已勾） | doc16 §3.4 D4 / V16-7 · architect design handoff | 2026-12-17 |

## 2026-12-17 · D5 类型级蓝图注册表（1 份）

> **来源**：doc16 §3.6（D5 / V16-6）+ `docs/architecture/18-tlm-unit-blueprint-registry-design.md`（v0.3）+ `.rddf/reviews/18-tlm-unit-blueprint-registry-design.md`（architect 设计交办）。
> **性质**：🟢 已立项（`openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/proposal.md` 已起草；`.openspec.yaml` + spec delta / design / tasks 待 builder P0 补齐，待 P0 批准 / builder 实施）；范围 = `ModuleFactory` 类型级蓝图注册表 + `CepMeshInterconnect` 解析接入 + 真实容器多实例隔离取证；⛔ 不含 R2 容器接入 / 官方默认蓝图 / D3-β / P5/P6/D6。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-d5-blueprint-registry](improvements/cpptlm-tlm-unit-d5-blueprint-registry.md) | P1 · ✅ 已实施并归档（2026-12-18 · `2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry` · 7/7 AC PASS · 实现 `17fc0f71` · doc16 V16-6 待 architect 回填） | doc16 §3.6 D5 / V16-6 · doc18 v0.3 · architect design handoff · metis 1 轮 | 2026-12-17 |

## 2026-12-18 · D5 测试缺口补齐（1 份）

> **来源**：D5（`cpptlm-tlm-unit-d5-blueprint-registry`，V16-6）已归档且 verifier **7/7 AC PASS** 后的测试覆盖审计 —— 3 处 AC 原文已声明、测试未直接断言的中级别边界缺口。
> **性质**：🟢 已立项（`openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/` 已建立 + proposal/design/tasks/`.openspec.yaml` 已落盘；待 P0 批准 / builder 实施）；范围 = 仅 `test/test_tlm_unit_blueprint_registry.cc` 测试增量（ApuSoC 显式 topology 正控 / 非法 `template` null+object / `BlueprintGuard` 非空旧值恢复）；⛔ 不含生产代码 / main spec（`skip_specs: true`）/ D5 已归档产物。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|

## 2026-12-18 · P5 叶子壳化试点（1 份）

> **来源**：doc15 §7 P5 / doc16 §5 D6 + `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（v0.2.1，oracle + critic APPROVE）+ `.rddf/reviews/19-tlm-unit-leaf-shell-pilot-design.md`（architect 设计交办）。
> **性质**：🟢 已立项（`openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/proposal.md` 已起草；design/tasks/`.openspec.yaml`/spec delta 待 builder P0/P1 补齐，待 builder 实施）；范围 = `CacheTLM` 经 `TlmUnitPacketShell` 壳化 + payload↔Cache Bundle 映射 + `Packet::cmd` 还原 + 装配期「Bundle 不越壳」守卫 + 试点/示例配置；⛔ 不含 P6 / D3-β / NICTLM / 多入向 / 自发事务 / 新 extension。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|

## 2026-12-19 · TlmUnit 通用基础设施拆 change（6 份）

> **来源**：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（v0.5）+ `docs/architecture/20-tlm-unit-design-container-infrastructure.md`（v0.5）· 拆分规格见 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`。
> **性质**：🟢 已立项待审（6 份 improvement + proposal 已落盘；待 metis → critic 审查；线性依赖序见规格表）；范围 = TlmUnit 通用基础设施（解析器/环检测/事务运行时/蓝图基座/典型模块/端到端场景）；⛔ 非零 latency/背压/timing/生产 watchdog 不在 v1。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-general-resolver](improvements/cpptlm-tlm-unit-general-resolver.md) | P1 | ADR-X.25 D25-2/D25-4（V25-2/V25-3/V25-7） | 2026-12-19 |
| [cpptlm-tlm-unit-root-cycle-detection](improvements/cpptlm-tlm-unit-root-cycle-detection.md) | P1 | ADR-X.25 D25-4（V25-7）· 依赖 general-resolver | 2026-12-19 |
| [cpptlm-tlm-unit-txn-runtime](improvements/cpptlm-tlm-unit-txn-runtime.md) | P1 | ADR-X.25 D25-3/D25-6（V25-4/5/6/10）· 依赖 general-resolver | 2026-12-19 |
| [cpptlm-tlm-unit-blueprint-base](improvements/cpptlm-tlm-unit-blueprint-base.md) | P1 | ADR-X.25 D25-5（V25-8）· 依赖 general-resolver/root-cycle/txn-runtime | 2026-12-19 |
| [cpptlm-tlm-unit-typical-modules](improvements/cpptlm-tlm-unit-typical-modules.md) | P1 | ADR-X.25 V25-1/V25-11~15 · 依赖前四个 change | 2026-12-19 |
| [cpptlm-tlm-unit-e2e-scenarios](improvements/cpptlm-tlm-unit-e2e-scenarios.md) | P1 | ADR-X.25 V25-16~18/V25-9~10 · 依赖前五个 change | 2026-12-19 |

## 2026-12-21 · TlmUnit hardening 拆 change（4 份）

> **来源**：`.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I1~I11 / AC-1~AC-9 / D1~D8）+ `docs/architecture/20-tlm-unit-design-container-infrastructure.md` + `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`；拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`。
> **性质**：✅ 已批准（2026-12-21 user 裁决 D1~D8 按推荐；审查链 metis 1 轮 + oracle 2 轮 + critic 2 轮 APPROVE）；待 builder P0 生成 proposal（串行 C1→C2→C3→C4；同时刻 active ≤1）。
> **范围**：TlmUnit 收口后硬化 —— reset 完整性（shell/基类/端口/参考模块 + C1 delta + 文档同步）· 端口声明 helper · 一致性（`beginSelfTxn`/`MemoryUnit`/文案）· 规格/文档/格式/索引；⛔ 不改契约行为（无 latency/背压/retry、冻结面/23 ABI/TxnBlock 不动、`--list-types` 65）；I12（tick 排序缓存/探针）在 backlog。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-reset](improvements/cpptlm-tlm-unit-reset.md) | P1 | hardening C1 / I1~I3 · AC-1~AC-3 + 共享 AC-9 | 2026-12-21 |
| [cpptlm-tlm-unit-port-helper](improvements/cpptlm-tlm-unit-port-helper.md) | P1 | hardening C2 / I4 · AC-4 + 共享 AC-9 · 依赖 reset | 2026-12-21 |
| [cpptlm-tlm-unit-consistency](improvements/cpptlm-tlm-unit-consistency.md) | P1 | hardening C3 / I5~I7 · AC-5 + 共享 AC-9 · 依赖 reset | 2026-12-21 |
| [cpptlm-tlm-unit-spec-doc-hygiene](improvements/cpptlm-tlm-unit-spec-doc-hygiene.md) | P1 | hardening C4 / I8~I11 · AC-6~AC-8 + 共享 AC-9 · 依赖前三 | 2026-12-21 |

## 2026-12-22 · TlmUnit 审计收口 backlog 登记（2 份待起草）

> **来源**：2026-12-22 TlmUnit 全量审计 + `.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I12 / `TlmUnitPacketPort*::send` 去重「移入 backlog」声明，`:55,168,189`）+ objective `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §1 D3。
> **性质**：⏳ 待起草（只登记，未立项，不占 KPI slot）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| `cpptlm-tlm-unit-i12-tick-cache-probe`（待起草） | P3 | hardening I12 · `TlmUnit::tick` 排序缓存 / 队列深度探针（无性能预算/判据） | 2026-12-22 |
| `cpptlm-tlm-unit-send-dedupe`（待起草） | P3 | hardening · `TlmUnitPacketPort*::send` 去重（可选微清理） | 2026-12-22 |

## 2026-12-22 · TlmUnit 审计收口 CL-1 草案（1 份）

> **来源**：2026-12-22 TlmUnit 全量审计残余 A1~A4；objective `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §5 row 1。
> **性质**：🟢 已起草 · metis 1 轮已回填（见 improvement `## metis 结论`）· 待 user 批准。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-spec-and-test-alignment](improvements/cpptlm-tlm-unit-spec-and-test-alignment.md) | P1 · ✅ **已归档**（2026-12-23；AC-1~AC-6 PASS；`2026-12-23-cpptlm-tlm-unit-spec-and-test-alignment`） | 审计 A1~A4（spec strict + stale Purpose 引用 + V17-13 假通过） | 2026-12-22 |

## 2026-12-23 · TlmUnit 审计收口 CL-2 / CL-3 草案（2 份）

> **来源**：2026-12-22 TlmUnit 全量审计残余 D1（CL-2）与 B6~B10 + D2（CL-3）；objective `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §5 row 2 / row 3。
> **性质**：✅ 已归档（2026-12-23；CL-2 / CL-3 verifier PASS；原批准 2026-12-23 user；metis 1 轮已回填）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-nested-port-error-path](improvements/cpptlm-tlm-unit-nested-port-error-path.md) | P1 · ✅ **已归档**（2026-12-23；AC-1~AC-5 PASS；`2026-12-23-cpptlm-tlm-unit-nested-port-error-path`） | 审计 D1（端口层错误名取装配路径） | 2026-12-23 |
| [cpptlm-tlm-unit-doc-guide-agents-sync](improvements/cpptlm-tlm-unit-doc-guide-agents-sync.md) | P2 · ✅ **已归档**（2026-12-23；AC-1~AC-6 PASS；`2026-12-23-cpptlm-tlm-unit-doc-guide-agents-sync`） | 审计 B6~B10 + D2（docs/guide + AGENTS + ONBOARDING + format） | 2026-12-23 |

## 2026-12-23 · TlmUnit backlog 复核更正与补登（4 份待起草）

> **来源**：2026-12-23 TlmUnit 剩余 backlog 复核（`followup-inbound-spontaneous-adr` 过期判定 + 2 处「ADR 称已登记 backlog 但 suggestions 无行」缺项 + 1 处范围外项无登记）。
> **性质**：⏳ 待起草（只登记，未立项，不占 KPI slot）。
> **复核维持不变**：`cpptlm-tlm-unit-send-dedupe` / `cpptlm-tlm-unit-i12-tick-cache-probe`（仍成立，见 2026-12-22 节）· D4（doc17 V17-17/V17-21 `deferral-rationale`）未到期（复核点 2027-03-22）。
> **已过期**：`cpptlm-tlm-unit-followup-inbound-spontaneous-adr`（见 2026-12-16 节，前置 ADR 已由 `ADR-X.25` 完成）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| `cpptlm-tlm-unit-d3-beta-external-plane`（待起草） | P2 · 暂缓 | `docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 D3-β（外部平面转换 + 多入向转发 + 单元自发事务边界）；承接已过期的 `cpptlm-tlm-unit-followup-inbound-spontaneous-adr`。前置已变：P5 叶子壳化 ✅ 2026-12-20 归档 · X.18 后续 ADR ✅ = `ADR-X.25`（Accepted 2026-12-22）；剩余前置 = 父链子树同批迁移或过渡态豁免 + architect 设计/ADR（doc16:214「另立 change / ADR」） | 2026-12-23 |
| `cpptlm-tlm-unit-v9-nested-shell-handle-regression`（待起草） | P3 | `ADR-X.18` 2026-12-18 SU 残余 #1（V-9「嵌套壳下 handle 逐位不变」子句无直接嵌套壳 packet-flow 证据；SU 称「backlog 登记见 `.rddf/improvement-suggestions.md`」，实测无行 ⇒ 本行补登）· `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md:253` | 2026-12-23 |
| `cpptlm-tlm-unit-production-watchdog`（待起草） | P3 | `ADR-X.25` D25-7 / `ADR-X.21` 残余⑤「生产 watchdog 仍登记 backlog」（实测 suggestions 无行 ⇒ 本行补登）；v1 仅以装配期跨层环检测 + 测试有界 watchdog 缓解 · `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md:15,85` | 2026-12-23 |
| `cpptlm-tlm-unit-nonzero-latency-backpressure-research`（待起草） | P3 · 暂缓 | `ADR-X.25` D25-6 / 范围外「非零 latency / 背压 / timing 调度 v1 明确不支持，未来另立调研/ADR」（实测无登记行 ⇒ 本行补登；无判据 ⇒ 维持登记）· `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md:15,74` | 2026-12-23 |

## 2026-12-24 · 架构文档审计 backlog 登记（2 份待起草）

> **来源**：`.rddf/reviews/arch-doc-audit-2026-12-24.md`（首轮架构文档审计 5 findings 复核 + 用户 2026-12-24 裁决：① 移入归档 + 登记 backlog；② 维持现状；③ 登记 backlog）。
> **性质**：⏳ 待起草（只登记，未立项，不占 KPI slot）。
> **已执行**：① 的移入归档本体已完成（11 份 📋 提案 ADR 移入 `docs-archived/adr/`，索引/链接/计数已同步）；本条只追踪**引用面收敛**。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-arch-doc-proposal-adr-convergence](improvements/cpptlm-arch-doc-proposal-adr-convergence.md)（2026-12-27 已起草 · **裁决已定：不复活，退役后统一改引用** per ADR-GOV-02 D3 · 待批准） | P2 | 用户 2026-12-24 裁决：11 份 📋 提案 ADR（DGPU-01~10 + X.12）移入 `docs-archived/adr/` 后，引用面尚未收敛 —— `AGENTS.md` KEY INVARIANTS 将 DGPU-05~09 当已实施契约引用 / `docs/architecture/07-coherence-exploration-platform.md:434` 等 `docs/adr/ADR-DGPU-06/08/09/...` 路径 / 多份 docs 内联反引号旧路径；需逐份决定「签发复活」或「退役」并同步引用面；**2026-12-28 裁决**：机制侧转出 rdd-workflow `make-adr-namespace-and-pointer-gate-configurable`（已立）—— 本仓侧保留「落配置 + 退役自建闸（**依赖通用件落地**）+ 379 处逐条处置」，政策本体 `ADR-GOV-02` 留本仓；**2026-12-28 裁决：builder 侧部分实施** —— **D6 闸已落地**（新建 `scripts/test/adr_pointer_resolution_check.py` · 4 判据面 + 基线只减不增 + 排除台账 + 6 项决定性变异自测 · 已注册 ctest）+ 前置① TSV v2（**先前已存在**）+ **收敛批次 1（AGENTS.md KEY INVARIANTS 12 处）+ 批次 2（代码注释 32 处）已完成**（按 D4 三分支改指 + 逐条处置记录落 `.rddf/reviews/adr-ref-convergence-2026-12-28.tsv`；v2 登记表 `II_code_comment` 37 → 6）；⛔ 未做：剩余 68 处（`II_spec` 39 需 RENAMED delta / `II_script` 29 / `pcie_display_device.hh` 5 处属零 diff 守卫）+ architect 面 203 处 + append-only 56 处 + 前置② Hub 核实（186 处需 Hub 读权限） | 2026-12-24 |
| `cpptlm-dgpu-board-status-conflict`（待起草） | P3 | 用户 2026-12-24 裁决登记 backlog：`docs/designs/dgpu-board/architecture.md:5` = `📋 提案` vs `docs/designs/dgpu-board/README.md:3` = `✅ v2.0 设计已通过 Oracle 二轮复审` 矛盾（以哪侧为准） | 2026-12-24 |

## 2026-12-26 · 工程健康度与技术债治理批次（9 份 · phase-12）

> **来源**：2026-12-25 全量健康检查（构建 546/546 · 0 error · **4235 warning** · ctest **230/237** · pytest **262/262**）。
> **目标文档**：[`objective-cpptlm-health-remediation`](roadmap/objectives/obj-cpptlm-health-remediation.md)（**修复顺序的唯一真源** · 9 change / 3 波 · 严格串行）。
> **执行序**：W1 同步面回归 → W2 质量闸与测试债 → W3 基线治理与结构重构。⛔ **C3 与 C9 同改 `src/core/` ⇒ 不得并行**。
> **边界**：⛔ 不改任何已签批 ADR 正文 · ⛔ 不改 ABI 语义（15 个函数）· ⛔ 不新建 `.disabled` 测试 · ⛔ 不改既有 spec 的 Requirement 语义。
> **审查轨迹**：metis gap 分析已由 planner 在起草阶段内联完成（每份 improvement 的 6 个检查面逐条落盘于「架构依据 / 范围 / Why / Acceptance / Capabilities / Impact」六段）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|

## 2026-12-27 · C4 收尾发现（2 份 · phase-12）

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-commit-gate-declaration](improvements/cpptlm-commit-gate-declaration.md) | P1 | C4 收尾实证（`.rddf/commit-gate.json` 不存在 ⇒ commit-gate 不设门禁；4 次提交在无验证门禁下完成）；**2026-12-28 裁决**：机制侧转出 rdd-workflow `add-commit-gate-cmake-ctest-candidate`（已立）—— 本仓侧**已实施**：声明已存在且生效（commit `b38c5691`，两闸实测绿）· 分层/排除理由落 `.rddf/commit-gate.md`（新建）· AC-5 红绿证据已取（scratch 仓，真仓零污染）· 3 项残留已裁决（粒度 = L1 快子集 / 6 条红闸**不**登记 `known_failures`（carrier 缺失 ⇒ 治理仓 D10② 使该字段整体失效）/ 并发 argv = 仓内包装脚本） | 2026-12-27 |
| [cpptlm-worktree-archive-sync](improvements/cpptlm-worktree-archive-sync.md) | P1 | C3/C4 worktree 实证（worktree 缺 gitignored `openspec/changes/archive/` 102 件 ⇒ CEP 契约测试假红）；**2026-12-28 裁决**：机制侧转出 rdd-workflow `add-worktree-context-parity-check`（已立）—— **本仓侧已实施**（3 个运行时依赖的归档目录 force-add 入库 + 新增防复发闸 `archive_runtime_dep_check.py`（3 判据面 + 4 变异自测 · 已注册 ctest）+ 登记册 §0.1 刷新 + 台账 Entry #590）；残留 = 方案 A 完整口径（全部 231 目录入库 vs 只入库运行时依赖面）待裁决 | 2026-12-27 |

## 2026-12-28 · Stream Bundle 叶子层首刀（1 份 · phase-1）

> **来源**：`docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`（Proposed · oracle APPROVE + critic APPROVE_WITH_CONDITIONS · 0 BLOCKER）· `docs/architecture/21-stream-bundle-leaf-design.md`（v0.2）· 用户 2026-12-28 三轮拍板（首个 IP、基类+backend 组合、JSON 选 backend 验证面、独立 CMake 开关、细粒度周期对齐、首刀范围）
> **审查轨迹**：metis 1 轮已回填（见 improvement `## metis 结论`：P0×6 + P1×8 全采纳）。
> **状态**：✅ 已批准（2026-12-28 user 指令「切planner 立 OpenSpec change」· 待 builder P0 生成 proposal）

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|

## 2026-12-29 · Stream Bundle 叶子层通用化 / 协议族扩展路径（1 份 · phase-1）

> **来源**：用户 2026-12-29 要求的 CppHDL 组件库全量覆盖核查 → `.rddf/reviews/ADR-X.26-component-library-coverage.md`（93 类组件逐条判定 + 桥接机制 API 验证）
> **性质**：✅ 已起草并获用户批准方案 A（2026-12-30；metis 1 轮已回填；待 builder P0 生成 OpenSpec change；不占 KPI slot）。
> **后续候选**（用户 2026-12-30 要求登记，不属本 change）：通用 variadic 槽模板 / `pack_words`、多接口聚合 / proto 族接入、跨进程 ABI/`layout_id` 详见 improvement `## 后续调研 / 提案候选`。
> **核心事实**：ADR-X.26 的**桥接机制**（`set_input_value(ch_in<...>, uint64_t)` + `get_port_value`）经全库验证**通用**（CppHDL 零 bundle 型端口、当前零 >64 位叶子端口）；不通用的是**类型层**——L2（固定 5 流 + 固定常量，非模板）/ Backend（`step(MemMappedSlaveLeafBase&)`）/ Behavioral FSM / 参数契约 全绑定 MemMapped ⇒ 扩展缝只剩 L1。
> **覆盖缺口**：完全覆盖 1/93（`ChMemMappedRamSlave`）；E2/E3/E4 可复用 1/93（`ChMemMappedRegBlock`，≈90%）；需多接口聚合模型 4/93（DCache/ICache/Fabric/CpuMemBridge）；需协议族新 L2 18/93（axi4 全族）；不适用内存事务叶子模型 69/93（cpu/ch-cpu/noc/chlib/ch-stream）。
> **收窄范围专项（2026-12-29 用户指定：`ch-*` + `interconnect/fabric` + `examples/ch-riscv-soc-common`）**：① **`interconnect/fabric` 内无任何通用 Stream 组件**（唯一 Component `MemMappedFabric` 全用 canonical flat，`grep ch_stream` 0 命中）；② **`ch-riscv-soc-common` example 零 `ch_stream`** —— 全部 canonical MemMapped 字段级 `<<=` 接线 + MemMapped 风格地址窗口 ⇒ **首刀选型（MemMapped）与 CppHDL 真实 SoC 装配模式一致**，首刀得到正面验证；③ **通用 Stream 族仅存在于 `ch-cpu` 内部流水线**（14/27 `ch-*` 组件），是*微架构*而非*SoC 集成*接口；④ **通用 Stream 族机制断裂**：`StreamInPorts<P>` 无 ≤64 封顶，实际 payload 宽 `IdEx≈230`/`ExMem≈160`/`MemWb≈130` bit ⇒ `set_input_value` 静默截断。
> **2026-12-29 增量裁决对账（选项 J / D26-8）**：「L2 模板化是可行扩展缝」这一初步读法**已被 oracle REJECT 修正**（`.rddf/reviews/ADR-X.26-l2-templating-option.md`）——**缝不是 L2 的模板化，而是「槽值/快照记录」与「CppHDL flat-leaf 桥接帮助件」两块薄机制**；L2 模板化**不解决** per-field 叶子映射/端口前缀、协议 FSM、>64-bit 桥接与多接口聚合，且模板化 Backend 接口**不省**派生 `step` 覆写签名。⇒ **本条目的已裁边界真源 = `ADR-X.26` 的选项 J 与 `D26-8`**；待裁决项以 `D26-8(d)` 与本条目 ②③⑥ 的交集为准。**首刀维持非模板；2026-12-30 已由 ADR-X.27 承接并创建 improvement 文件（5 段草稿 + 后续候选），已获用户批准方案 A 且 metis 已回填，待 builder P0 生成 OpenSpec change。**
> **待裁决点**：① **已由 D26-8 裁决并移交**（首刀窗口不采用槽层模板化；后续若抽公共槽模板须按 D26-8(d)③：通道描述含 `Dir`+`Payload`、**单 `PayloadT` 不得作为异构族通用解**、保留具名访问器、类型绑定用精确返回类型相等）——⛔ 原表述「流槽模板化 `StreamLeafBase<N, PayloadT>`」**已废止**，单 `PayloadT` 仅适用同构通道；② 多接口聚合模型（**接口组组合** 优于扁平 variadic L2 继承，须实证）—— MemMapped 族内下一需求，**优先级高于通用 Stream 族**；③ sideband 通道模型（`direct_*`/`wr_obs_*`/`rd_se_*`/`*_err`/irq 外设信号）；④ Leaf 类爆炸量级（F-4：`RegSpecT` 为用户类型 ⇒ 每 RegSpec 表一个新 C++ 类型）；⑤ 「叶子宽度 ≤64 bit」机制边界需在文档显式声明（`set_port_value` 对 >64 位静默截断）—— **对 canonical MM 族成立、对通用 Stream 族不成立**；⑥ 下一个组件族优先级排序（**MemMapped 派生族**（多接口/RegBlock）vs **proto 族**（APB/AXI4-Lite，对齐 example 外层）vs **通用 Stream 族**（ch-cpu 内部，payload>64 需 multi-word 桥接））。
> **⚠ 评审预算**：ADR-X.26 oracle(1+1)/critic(1) 额度已用尽；若后续改动其**决策正文**需用户批准新一轮 critic。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-stream-bundle-leaf-generalization](improvements/cpptlm-tlm-unit-stream-bundle-leaf-generalization.md) | P2 | ADR-X.26 组件库覆盖核查（`.rddf/reviews/ADR-X.26-component-library-coverage.md`）· ADR-X.27（Proposed · oracle→critic APPROVE）· 用户 2026-12-30 批准方案 A 并要求登记后续候选 | 2026-12-30 |

## 2026-12-30 · RegBlock 寄存器描述单一真源（ChRegSpec + 生成纯 C++ 表）（1 份 · phase-1）

> **来源**：`ADR-X.28`（Proposed · oracle 2 轮 REJECT→APPROVE + critic arch 档 APPROVE_WITH_CONDITIONS，0 BLOCKER · `.rddf/reviews/ADR-X.28.md`）；用户 2026-12-30 拍板 B-1。
> **性质**：✅ 已完成并归档（2026-12-30 归档 · 归档 commit `5e4a4900` · 验收报告 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md` · ADR-X.28 已转 `Accepted`）。
> **前置（architect 已完成，不属本 change）**：`ADR-X.28` 落盘 + 审稿报告；`ADR-X.27` Tier 2 部分取代补丁（横幅/SU/修订记录）；`docs/adr/README.md` 索引重生成 + §6.1 取代链登记。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| [cpptlm-tlm-unit-regblock-spec-single-source](improvements/cpptlm-tlm-unit-regblock-spec-single-source.md) | P2 | ADR-X.28（Accepted · oracle→critic 双审 0 BLOCKER）· 用户 2026-12-30 拍板 B-1 | 2026-12-30 |

## 2026-12-30 · RegBlock 收口遗留 backlog（1 份待起草）

> **来源**：`.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md` AC-5 附注（预存无关缺陷，本 change 未触碰）；用户 2026-12-30 裁决「登记 backlog」。
> **性质**：⏳ 待起草（只登记，未立项，不占 KPI slot）。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| `cpptlm-examples-cmake-build-tests-off-fix`（待起草） | P2 | `examples/CMakeLists.txt:208` `add_dependencies(cpptlm_tests ...)` 引用不存在的 target ⇒ `BUILD_TESTS=OFF`（examples 默认 ON）时 configure 失败；当前绕行 = 同时 `-DBUILD_EXAMPLES=OFF`；与 RegBlock spec change 无关（验收报告 AC-5 附注） | 2026-12-30 |

## 2026-12-31 · TlmUnit/StreamBundle 侧可复用流量发生器方向（1 份待起草）

> **来源**：用户 2026-12-31 讨论 —— 新 TLM 系统（替代 `tlm_legacy` 的 `TrafficGenTLM`）：基于 **TlmUnit 壳 + Stream Bundle 叶子层** 的可复用流量发生器；Stream Bundle 叶子层可接 CppHDL 设备（如 CppHDL `ch-verify` 的 `MemMappedDriver`，`include/ch-verif/ch_verif_mem_mapped.h`），探索「TlmUnit 流量发生器 + CppHDL 后端驱动」。
> **性质**：⏳ 待起草（只登记，未立项，不占 KPI slot；**前置未决** = TlmUnit 壳形态与多拍背压 Packet 面映射（doc21 §9 三问）· initiator/master 侧叶子基类缺失（现 L2 `MemMappedSlaveLeafBase` 只覆盖 slave 侧）· 多接口聚合模型 ADR）。
> **注意**：CppHDL 侧 `MemMappedDriver`/`MemMappedBfm` 是测试用 BFM（直接驱 CppHDL 设计信号），不是可综合 module；与 TLM `CppHdlBackend`（叶侧驱 CppHDL 设备）不可对同一 DUT 双重驱动 ⇒ 需先定两侧角色/仿真域边界。

| Improvement | Priority | 来源 | 创建日期 |
|---|---|---|---|
| `cpptlm-tlm-unit-traffic-generator`（待起草） | P2 | 用户 2026-12-31 讨论：TlmUnit 壳 + Stream Bundle 叶子层的可复用流量发生器，后端可走 CppHDL（ch-verify `MemMappedDriver`） | 2026-12-31 |
