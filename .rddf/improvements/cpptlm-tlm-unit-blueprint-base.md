---
name: cpptlm-tlm-unit-blueprint-base
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - cpptlm-tlm-unit-general-resolver
  - cpptlm-tlm-unit-root-cycle-detection
  - cpptlm-tlm-unit-txn-runtime
  - ADR-X.25
  - ADR-X.17
  - docs/architecture/18-tlm-unit-blueprint-registry-design.md
来源: "ADR-X.25 v0.5（D25-5 通用蓝图基座与多 bank）+ docs/architecture/20-tlm-unit-design-container-infrastructure.md v0.5 §5.2"
生成时间: 2026-12-19
状态: "✅ **已完成并归档**（2026-12-20 归档） · 原记录：✅ **已批准**（2026-12-19 user 条件授权「审查通过后实施」；metis 1 轮 + critic 2 轮 APPROVE）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-blueprint-base

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` v0.5 D25-5（蓝图基座/冲突规则/多 bank）。
- 契约正文：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` v0.5 §5.2 / §6（最小 helper 面）。
- 判据：ADR-X.25 `V25-8`。
- 既有决策边界：`doc16 §3.3/§3.6` 蓝图契约（D1/D5）· `doc18` 类型级蓝图注册表 · `ADR-X.17` `param_admission` · `ADR-X.22` D1 单次 `instantiateAll` 方向。

## 范围

- **In Scope**：
  - 通用 TlmUnit 蓝图基座：蓝图加载/契约校验（非空 `modules`、禁 `outputs`/`inputs`、`JsonIncluder`、保留内部 `connections`）下沉 `TlmUnit` 基类/强制 helper；**单次** `instantiateAll` 前合并/决定 inline `modules` vs 蓝图。
  - 复用类型级默认蓝图注册表与实例 `params.template` 覆盖/空抑制语义；冲突规则：inline `modules` + 生效蓝图（非空 `params.template` 或默认蓝图）⇒ 硬错误；`params.template=""` 显式空抑制 + inline `modules` 合法；`param_admission` 准入（含嵌套 `SimModule` 递归 `simulate_instantiate` / `template` 登记）。
  - 多 bank = 同一 TlmUnit 类型/蓝图多次实例化：每实例独立 `internal_factory`/状态/端口绑定/`do_reset`；JSON 分别连接；不得依赖会丢 `connections` 的 `copy_blueprint_instances` 有损路径；v1 不强制 `count` 批量语法。
  - 蓝图内部 `connections` 遵循 §5.1 解析器；蓝图不声明外部端口；宿主用别名/路径连接内部端口。
- **Out of Scope**：
  - ⛔ 递归解析器/端口声明/别名（→ `cpptlm-tlm-unit-general-resolver`）；环检测（→ `cpptlm-tlm-unit-root-cycle-detection`）；事务运行时（→ `cpptlm-tlm-unit-txn-runtime`）。
  - ⛔ 典型模块与端到端示例（→ `cpptlm-tlm-unit-typical-modules`、`cpptlm-tlm-unit-e2e-scenarios`）。
  - ⛔ 不迁移 `CepMeshInterconnect` 等既有自定义容器到新基座（另案）；不新增 `count` JSON 语法；不改冻结面/23 ABI/`TxnBlock` 8 字段/身份 codec。

## Why

类型级蓝图注册表/契约（D1/D5）已落地但仅少数容器消费；`SimModule::simulate_instantiate` 与 `ModuleFactory` 不自动消费 `getBlueprint`；`CepMeshInterconnect` 先基类后二次 `instantiateAll` 会覆盖首批实例；`copy_blueprint_instances` 会丢蓝图 `connections`；通用 TlmUnit 蓝图/多 bank 复用未纳入统一契约。ADR-X.25 D25-5 已定契约；本 change 落地通用 TlmUnit 蓝图基座。

## What Changes

**In Scope**：见上「范围」。  
**Out of Scope**：见上。

## Capabilities

- TlmUnit 类型/实例通过蓝图（默认注册/`params.template`/空抑制）或 inline `modules` 单次装配；冲突硬错误可机判。
- 多 bank 独立状态/端口/`do_reset` 互不串扰；蓝图内部 `connections` 保留生效。

## Impact

- **实现**：`include/core/tlm_unit.hh`（蓝图基座/单次 instantiateAll helper）、`src/core/module_factory.cc`（蓝图解析/冲突规则/嵌套递归 `simulate_instantiate`）、`include/utils/blueprint_contract.hh`（如需复用 helper）、`include/core/param_admission.hh`（嵌套登记如需要）；`test/` 相关蓝图/多实例测试。
- **契约同步**：`tlm-unit-assembly-surface` delta（builder P0/P1 落，列明 Requirement/Scenario 名）；`doc16`/`docs/architecture/18-tlm-unit-blueprint-registry-design.md` 状态指针/`ADR-X.25` SU；`docs/architecture/20-...`/README 状态指针。
- **零回归面**：按 split §3 共享门禁（`[tlm_unit]` 全量 + `[blueprint_registry]`/`[m4]`/`[legacy-path]` + `--list-types --json` 快照 diff 为空 + 4 冻结头/23 ABI/`tlm_unit_codec.hh` 文件级零 diff + 回基线快照）。
- **风险/回滚**：单 change 可 revert；与 `CepMeshInterconnect` 既有二次 `instantiateAll` 范式隔离（回归门禁）；依赖 #2/#3，串行合并。

## Acceptance

- [ ] **AC-1（V25-8 蓝图基座）**：TlmUnit 蓝图经基座加载/契约校验（非空 `modules`、禁 `outputs`/`inputs`、`JsonIncluder`、保留内部 `connections`）；单次 `instantiateAll` 决定 inline vs 蓝图；蓝图内部 `connections` 生效（不丢）；单次装配不重复创建子实例/不重复绑 pair（计数断言）。
- [ ] **AC-2（V25-8 冲突与覆盖语义 + 准入/包含边界）**：inline `modules` + 非空 `params.template`/默认蓝图 ⇒ 硬错误；`params.template=""` 空抑制 + inline `modules` 合法；类型默认蓝图 + 实例覆盖/空抑制语义正确；`param_admission` 未登记消费行为按 `ADR-X.17` 钉死测试 + 嵌套 `SimModule` 递归登记测试；`JsonIncluder` 边界（相对路径基准/缺文件/循环/深度 + include 后 `connections` 保留）；`CepMeshInterconnect` 既有范式零回归。
- [ ] **AC-3（V25-8 多 bank 隔离）**：同一 TlmUnit 类型/蓝图实例化 ≥2 bank，内部 ChStream 状态与端口绑定独立互不串扰；JSON 分别连接不同 bank；每 bank 独立 `do_reset`（在途包排空、状态清空、互不影响；单 bank reset 不重置全局水位）；跨 bank 迟到响应不得完成另一 bank 同 handle。
- [ ] **AC-4（负例/原子性/零回归）**：蓝图自引用/循环 include、`modules` 非对象/空、含 `outputs`/`inputs`、内部实例名冲突、内部 `connections` 引用未声明模块均硬错误；装配失败原子性（无残留半实例/pair/边）；`copy_blueprint_instances` 有损路径未被新路径依赖（静态/测试守卫）；按 split §3 门禁。
- [ ] **AC-5（契约同步，builder P0/P1 后验）**：`tlm-unit-assembly-surface` delta 落位（列名）；相关文档/ADR SU 清单；builder 补齐后 `openspec validate cpptlm-tlm-unit-blueprint-base --strict` 通过。

## 审查轨迹（metis 1 轮 + critic 2 轮 · 2026-12-19）

- **critic（plan 档）**：第 1 轮 REJECT（1 BLOCKER：p5 前置/共享文件未列；3 SHOULD_FIX + 4 NIT）→ 已修 → 闭合复审 **APPROVE / mergeable: yes / scope_exceeded: false / 0 BLOCKER**。
- **metis（1 轮）**：

- metis 对本批 6 份合并审查（P0×10 / P1×5 / P2×3）；本份处置：已补依赖 root-cycle + txn-runtime、`siblings` 对称、doc18 确切路径、`param_admission` 行为与嵌套测试、`JsonIncluder` 边界、蓝图负例/原子性、单次 instantiateAll 计数断言、`copy_blueprint_instances` 守卫、跨 bank 迟到响应隔离。
- 拆分规格（V25 归属矩阵 / 共享门禁 / 裁决 / 依赖顺序）：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`。
