---
name: cpptlm-tlm-unit-e2e-scenarios
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - cpptlm-tlm-unit-general-resolver
  - cpptlm-tlm-unit-root-cycle-detection
  - cpptlm-tlm-unit-txn-runtime
  - cpptlm-tlm-unit-blueprint-base
  - cpptlm-tlm-unit-typical-modules
  - ADR-X.25
来源: "ADR-X.25 v0.5 Verification V25-16~V25-18 + V25-9/V25-10 门禁收口 + doc20 §8.2"
生成时间: 2026-12-19
状态: "✅ **已完成并归档**（2026-12-20 归档） · 原记录：✅ **已批准**（2026-12-19 user 条件授权「审查通过后实施」；metis 1 轮 + critic 2 轮 APPROVE）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-e2e-scenarios

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` v0.5 Verification `V25-16`~`V25-18`（端到端典型协同示例）+ `V25-9`/`V25-10`（横向门禁）。
- 契约正文：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` v0.5 §8.1/§8.2。
- 依赖：前五 change 全部完成；典型模块参考实现（`examples/tlm_unit_modules/`）+ 基础设施。
- 共享门禁：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md` §3。

## 范围

- **In Scope**：
  - **V25-16 L1 最小读写事务链**：读写事务发生模块 → 透传/变换模块 → 内存接收模块 → 响应沿同一 pair 反向回发生模块；先写后读逐字段（address/data/cmd/is_write，逐字段变异验证）；handle 配对；**同 tick 调用栈立即回响应（重入）与乱序响应**均正确；无串扰；账本/池回基线（快照比较）。
  - **V25-17 L2 多入口并发读写拓扑**：≥2 个读写事务发生模块（含一个自发事务发生模块）→ 分流/汇合与仲裁/交叉开关 → ≥2 个内存接收模块；并发多 outstanding 乱序；响应按 handle 回正确来源模块；读写值互不串扰；同 handle 冲突 fail-loud；自发与入向并存；账本/池回基线；有界 watchdog。
  - **V25-18 L3 层次化多 bank 端到端系统**：顶层 TlmUnit 层次容器（递归别名/全路径）封装 ≥2 bank（蓝图与多实例均覆盖，每 bank 内含透传+内存接收子模块）+ 顶层读写事务发生模块；跨层端到端正确、bank 状态独立、每 bank 独立 `do_reset`、外部仅 Packet/Bundle 不越壳、跨层环/别名负例 fail-loud。
  - **V25-9 横向门禁收口**：全量零回归（`[tlm_unit]` 新模型口径 + `[blueprint_registry]`/`[m4]`/`[legacy-path]` + `[pcie]`/`[cep]`/`[dgpu_soc_timing]`/`[simmodule]`/`[chstream]`/`[phase6]`）；Debug+ASan 0 UAF/0 F-3 泄漏；`--list-types --json` 快照 diff 为空/白名单一致；4 冻结头 + 23 ABI + `tlm_unit_codec.hh` 文件级零 diff；`TxnBlock` 8 字段不变。
  - **V25-10 门禁收口**：TlmUnit Packet `latency != 0`（含 dotted/递归）硬错误；无 timing API 承诺；内部 ChStream tick 不变；`TlmUnit::tick()` 稳定顺序可复现；有界 watchdog。
- **Out of Scope**：
  - ⛔ 不重复实现/改动前五 change 的基础设施或典型模块参考实现（若发现缺口按 `implementation_gap`/`plan_drift` 路由，须显式说明否则不顺手改）。
  - ⛔ 不引入非零 latency/背压/retry/timing/生产 watchdog；不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh`。

## Why

ADR-X.25 用户要求把「典型模块协同的端到端示例」作为更全面的验收判据（V25-16~18）。前五个 change 提供基础设施与单模块阶梯；本 change 用真实读写事务链与多入口/层次化系统做最终协同验收并收口横向门禁。

## What Changes

**In Scope**：见上「范围」。  
**Out of Scope**：见上。

## Capabilities

- 真实读写事务链（发生→透传→内存接收）端到端可运行并通过逐字段断言。
- 多入口并发读写拓扑与层次化多 bank 端到端系统可运行，覆盖乱序/重入/并发/层次化负例。
- 全量零回归与冻结面最终收口。

## Impact

- **实现**：`test/test_tlm_unit_e2e_scenarios*.cc`（或等价测试载体）+ 复用 `examples/tlm_unit_modules/` 参考实现；如需 fixtures/内存接收模块等仅测试内或参考实现内；文档/判据回填（`ADR-X.25` V25 勾选由 architect/verifier 归档时回填）。
- **零回归面**：按 split §3 全量门禁。
- **风险/回滚**：单 change 可 revert；若暴露前五 change 缺口按路由处理。

## Acceptance

- [ ] **AC-1（V25-16）**：最小读写事务链（发生→透传→内存接收）；先写后读 address/data/cmd/is_write 逐字段（逐字段变异验证）；handle 配对；同 tick 重入与乱序响应均正确；无串扰；账本/池回基线（快照）。
- [ ] **AC-2（V25-17）**：≥2 发生（含自发）→ 分流/汇合/仲裁 → ≥2 内存接收；并发多 outstanding 乱序；按 handle 回正确来源；互不串扰；同 handle 冲突 fail-loud；自发与入向并存；账本/池回基线；有界 watchdog。
- [ ] **AC-3（V25-18）**：顶层层次容器 + ≥2 bank（蓝图与多实例均覆盖）+ 顶层发生模块；跨层端到端正确；bank 独立；独立 `do_reset`；外部仅 Packet/Bundle 不越壳；跨层环/别名负例 fail-loud。
- [ ] **AC-4（V25-9 横向门禁收口）**：全量标签回归全绿（含覆盖下限快照）；Debug+ASan 0 UAF/0 F-3 泄漏；`--list-types --json` 快照 diff 为空/白名单一致；4 冻结头 + 23 ABI + `tlm_unit_codec.hh` 文件级零 diff；`TxnBlock` 8 字段不变；旧 `TlmUnitPacketShell` 示例可加载运行。
- [ ] **AC-5（V25-10 门禁收口 + 路由纪律）**：latency 硬错误、无 timing API、tick 稳定顺序、watchdog 门禁全项通过；不修改前五 change 基础设施实现（薄 glue 或必要修复须显式说明并回归其判据）。

## 审查轨迹（metis 1 轮 + critic 2 轮 · 2026-12-19）

- **critic（plan 档）**：第 1 轮 REJECT（1 BLOCKER：p5 前置/共享文件未列；3 SHOULD_FIX + 4 NIT）→ 已修 → 闭合复审 **APPROVE / mergeable: yes / scope_exceeded: false / 0 BLOCKER**。
- **metis（1 轮）**：

- metis 对本批 6 份合并审查（P0×10 / P1×5 / P2×3）；本份处置：已承接原 typical-modules-e2e 的 V25-16~18 与 V25-9/V25-10 门禁收口；补 V25-16 乱序响应、V25-17/18 最小基数、V25-9 全量门禁与 `--list-types` 快照、路由纪律。
- 拆分规格（V25 归属矩阵 / 共享门禁 / 裁决 / 依赖顺序）：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`。
