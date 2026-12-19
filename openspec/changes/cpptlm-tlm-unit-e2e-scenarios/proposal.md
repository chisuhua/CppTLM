# cpptlm-tlm-unit-e2e-scenarios

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-e2e-scenarios
**siblings**: [cpptlm-tlm-unit-general-resolver, cpptlm-tlm-unit-root-cycle-detection, cpptlm-tlm-unit-txn-runtime, cpptlm-tlm-unit-blueprint-base, cpptlm-tlm-unit-typical-modules]

## Why

ADR-X.25 要求把「典型模块协同的端到端示例」作为更全面的验收判据（V25-16~18），并由最终 change 收口 V25-9/V25-10 横向门禁。前五 change 提供基础设施与典型模块；本 change 提供真实读写事务链、多入口并发拓扑与层次化多 bank 端到端系统验收。

## What Changes

**In Scope**:

- V25-16 L1 最小读写链（发生→透传→内存接收）：先写后读逐字段+变异；handle 配对；同 tick 重入与乱序响应；账本/池快照回基线。
- V25-17 L2 多入口并发读写拓扑：≥2 发生（含自发）→ 分流/汇合/仲裁 → ≥2 内存接收；乱序按 handle 回正确来源；冲突 fail-loud；watchdog。
- V25-18 L3 层次化多 bank 端到端：顶层容器 + ≥2 bank（蓝图/多实例均覆盖）+ 顶层发生模块；状态独立/独立 reset/Bundle 不越壳/环与别名负例。
- V25-9 横向门禁收口（全量回归/ASan/list-types 快照/冻结面/23 ABI/codec/TxnBlock）。
- V25-10 门禁收口（latency 硬错误/无 timing API/tick 稳定顺序/watchdog）。

**Out of Scope**:

- ⛔ 不重复实现/改动前五 change 基础设施或参考模块；缺口按 `implementation_gap`/`plan_drift` 路由。
- ⛔ 不引入非零 latency/背压/retry/timing/生产 watchdog；不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh`。

## Capabilities

- 真实读写事务链端到端可运行并通过逐字段断言。
- 多入口并发读写与层次化多 bank 端到端系统可运行并覆盖乱序/重入/负例。
- 全量零回归 + 冻结面最终收口。

## Impact

- **实现**：`test/test_tlm_unit_e2e_scenarios*.cc`（或等价测试载体）；复用 `examples/tlm_unit_modules/` 参考实现；测试内 fixtures；文档/判据回填。
- **零回归面**：按 split §3 全量门禁。
- **风险/回滚**：单 change 可 revert；依赖前五 change，串行合并。

## Acceptance

- [ ] **AC-1（V25-16）**：最小读写链；逐字段+变异；handle 配对；同 tick 重入与乱序；无串扰；账本/池快照回基线。
- [ ] **AC-2（V25-17）**：多入口并发读写拓扑；乱序回正确来源；互不串扰；冲突 fail-loud；自发与入向并存；watchdog。
- [ ] **AC-3（V25-18）**：层次化多 bank 端到端；蓝图/多实例均覆盖；独立 reset；Bundle 不越壳；负例 fail-loud。
- [ ] **AC-4（V25-9）**：全量回归（覆盖下限快照）+ ASan + `--list-types` 快照 + 冻结面/23 ABI/codec/TxnBlock 全项 + **旧 `TlmUnitPacketShell` 示例配置可加载运行**。
- [ ] **AC-5（V25-10 + 路由纪律）**：latency/无 timing API/tick 稳定顺序/watchdog 门禁；默认不改前五 change 实现——必要修复须走路由（`implementation_gap`/`plan_drift`）并回归其判据。
