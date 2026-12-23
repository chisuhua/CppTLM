---
name: cpptlm-tlm-unit-typical-modules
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
  - ADR-X.25
来源: "ADR-X.25 v0.5 Verification V25-1 + V25-11~V25-15 + doc20 §6/§8（L0~L3 典型逻辑模块）"
生成时间: 2026-12-19
状态: "✅ **已完成并归档**（2026-12-20 归档） · 原记录：✅ **已批准**（2026-12-19 user 条件授权「审查通过后实施」；metis 1 轮 + critic 2 轮 APPROVE）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-typical-modules

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` v0.5 Verification `V25-1`、`V25-11`~`V25-15`；`docs/architecture/20-tlm-unit-design-container-infrastructure.md` v0.5 §6/§8。
- 拆分依赖：`general-resolver` → `root-cycle-detection` → `txn-runtime` → `blueprint-base`（前置四 change 完成后方可实施）。
- 共享门禁/交付形态裁决：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md` §3/§4.5/§4.6。

## 范围

- **In Scope**：
  - **V25-1 通用基类与内部任意 ChStream/Bundle**：非 `TlmUnitPacketShell` 的自定义 `TlmUnit` 子类 + 内部 `ChStreamModuleBase`/自定义 Bundle 逻辑；JSON 实例化完成外部 Packet↔内部业务往返（逐字段断言 + 逐字段变异验证）。
  - **V25-11 L0 透传/变换模块（无状态）**：1 Target + 1 Initiator；直通与字段变换**均覆盖**（两个模块或参数化变体）；另含**无内部 ChStream**独立正控；逐字段 + 变异判红。
  - **V25-12 L1 分流/汇合模块**：`1 Target → N Initiator` splitter **与** `M Target → 1 Initiator` merger **均实现**；多路无串扰/同 handle 冲突 fail-loud/汇合回正确来源端口。
  - **V25-13 L2 仲裁/交叉开关模块**：N Target ↔ M Initiator（最小基数显式：N≥2、M≥2）；路由表 + 仲裁（固定与轮询均覆盖，或 tasks 明确选一+正控）；多 outstanding 乱序按 handle 配对；逐 handle `cmd`+payload；有界 tick watchdog（共享 helper）。
  - **V25-14 L2 有状态服务模块**：tick 驱动状态机（计数器/FIFO/周期生成器）+ 自发事务；明确产生节奏与有限停止条件 + 外部入向并发断言；另以寄存器类**无自发**有状态响应模块作正控。
  - **V25-15 L3 层次化多 bank 系统**：顶层 TlmUnit 嵌套 2~3 层；蓝图与同类多实例**均覆盖**（至少一组经蓝图）；递归别名 + 全路径；各 bank 独立、独立 `do_reset`、环/别名负例、外部仅 Packet/Bundle 不越壳。
  - **交付形态**：可编译参考实现落 `examples/tlm_unit_modules/`（header-only；编进测试目标；**不注册进生产 `cpptlm_sim` 注册表** ⇒ `--list-types --json` 快照 diff 为空；若改落 `include/tlm/` 并注册，须在 tasks 列具体类型名白名单并更新快照）；CMake 显式源注册；如需 configs 则过 `config_type_registration_check.sh` / `validate_topology` 对账。
- **Out of Scope**：
  - ⛔ 端到端协同示例（V25-16~18）→ `cpptlm-tlm-unit-e2e-scenarios`。
  - ⛔ 不重复实现前四个 change 基础设施；前置缺口按 `implementation_gap`/`plan_drift` 路由，不顺手改。
  - ⛔ 不引入非零 latency/背压/retry/timing/生产 watchdog；不新增 JSON 端口声明/平行端口族；不改内部 ChStream tick 语义；不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh`。
  - ⛔ **不得修改前四个基础设施 change 的文件**（除接入必需的薄 glue，若必要须说明并回归其判据）。

## Why

ADR-X.25 用户要求把「从简单到复杂的典型逻辑模块设计」作为验收判据。除基础设施判据外，需可编译参考模块 + L0→L3 阶梯证明 TlmUnit 基类可用（模块作者无需通用壳）。本 change 覆盖典型逻辑模块部分；端到端协同示例另立 change。

## What Changes

**In Scope**：见上「范围」。  
**Out of Scope**：见上。

## Capabilities

- 用户可直接基于 `TlmUnit` 基类编写五类典型逻辑模块（透传/变换、分流/汇合、仲裁/交叉开关、有状态自发事务、层次化多 bank），并提供可编译参考实现。
- L0~L3 能力阶梯（模块形态）可机判通过，含逐字段变异与负例。

## Impact

- **实现**：`examples/tlm_unit_modules/`（参考实现，header-only）；`test/test_tlm_unit_typical_modules*.cc`（含共享有界 tick watchdog helper、逐字段变异断言）；CMake 显式源注册；如需 `configs/` 新增则同步配置类型注册/拓扑验证闸；文档指针（`docs/architecture/20-...`/README 状态由 architect 回填）。
- **零回归面**：按 split §3 共享门禁；本 change 结束时 `[tlm_unit]`（含新参考模块测试）全绿。
- **风险/回滚**：单 change 可 revert（参考实现 + 测试）；前置基础设施缺口按路由处理不扩面。

## Acceptance

- [ ] **AC-1（V25-1 + V25-11 L0）**：自定义 TlmUnit 子类 + 内部任意 ChStream/Bundle 往返（逐字段 + 逐字段变异验证）；透传与字段变换**均覆盖**；无内部 ChStream 透传/变换独立正控；Bundle 不越壳；端口/池零泄漏。
- [ ] **AC-2（V25-12 L1）**：splitter **与** merger 均实现；多路响应无串扰、同 handle 冲突 fail-loud、汇合回正确来源端口。
- [ ] **AC-3（V25-13 L2）**：N≥2 Target ↔ M≥2 Initiator 路由表 + 仲裁（固定/轮询均覆盖或 tasks 钉死）；多 outstanding 乱序逐 handle `cmd`+payload；共享有界 tick watchdog。
- [ ] **AC-4（V25-14 L2）**：tick 状态机 + 自发事务（默认根身份/完成归属/账本收口/复位清状态/无泄漏；节奏与有限停止条件明确；外部入向并发）；寄存器类无自发正控。
- [ ] **AC-5（V25-15 L3）**：2~3 层嵌套 + 蓝图与同类多实例均覆盖 + 递归别名；bank 独立、独立 `do_reset`、环/别名负例、Bundle 不越壳。
- [ ] **AC-6（交付形态 + 变异机制）**：参考实现落 `examples/tlm_unit_modules/` 且编进测试目标、不注册进生产注册表；`--list-types --json` 快照 diff 为空；CMake 显式源；如新增 configs 过类型注册/拓扑对账；逐字段变异按 split §4.6 机制验证（注入最小变异 → 对应用例必红 → 还原；不可自动化项显式标人工审查项）。
- [ ] **AC-7（零回归/冻结面）**：按 split §3 门禁（`[tlm_unit]` 全绿 + 指定回归 + `--list-types` 快照 + 4 冻结头/23 ABI/`tlm_unit_codec.hh` 文件级零 diff）；本 change 不修改前四 change 基础设施实现（薄 glue 须说明）。

## 审查轨迹（metis 1 轮 + critic 2 轮 · 2026-12-19）

- **critic（plan 档）**：第 1 轮 REJECT（1 BLOCKER：p5 前置/共享文件未列；3 SHOULD_FIX + 4 NIT）→ 已修 → 闭合复审 **APPROVE / mergeable: yes / scope_exceeded: false / 0 BLOCKER**。
- **metis（1 轮）**：

- metis 对本批 6 份合并审查（P0×10 / P1×5 / P2×3）；本份处置：已从原 typical-modules-e2e 拆分（原体量过大）；定交付落点 `examples/tlm_unit_modules/`（不注册生产 ⇒ `--list-types` 快照 diff 为空）、变异机制（split §4.6）、V25-11 无 ChStream 正控、V25-13 基数/仲裁策略、V25-14 节奏/并发、补禁止改前四基础设施 change 的门禁。
- 拆分规格（V25 归属矩阵 / 共享门禁 / 裁决 / 依赖顺序）：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`。
