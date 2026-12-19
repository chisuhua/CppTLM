# cpptlm-tlm-unit-typical-modules

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-typical-modules
**siblings**: [cpptlm-tlm-unit-general-resolver, cpptlm-tlm-unit-root-cycle-detection, cpptlm-tlm-unit-txn-runtime, cpptlm-tlm-unit-blueprint-base, cpptlm-tlm-unit-e2e-scenarios]

## Why

ADR-X.25 要求把「从简单到复杂的典型逻辑模块设计」作为验收判据（V25-1 + V25-11~15）。需可编译参考模块 + L0→L3 阶梯证明 TlmUnit 基类可用；端到端协同示例另立 change。

## What Changes

**In Scope**:

- V25-1 通用 TlmUnit 子类 + 内部任意 ChStream/Bundle 往返（逐字段 + 变异）。
- V25-11 L0 透传/变换模块（直通与变换均覆盖 + 无内部 ChStream 正控）。
- V25-12 L1 分流/汇合模块（splitter 与 merger 均实现）。
- V25-13 L2 仲裁/交叉开关模块（N≥2↔M≥2；路由 + 仲裁；多 outstanding 乱序；watchdog）。
- V25-14 L2 有状态服务模块（tick 状态机 + 自发事务；寄存器类无自发正控）。
- V25-15 L3 层次化多 bank 系统（蓝图与多实例均覆盖；递归别名；独立 `do_reset`）。
- 参考实现落 `examples/tlm_unit_modules/`（header-only，编进测试目标，不注册生产注册表 ⇒ `--list-types` 快照 diff 为空）；CMake 显式源；configs 如需过类型注册/拓扑对账。
- 变异机制按 split §4.6（逐字段断言 + 注入最小变异必红还原；不可自动化项标人工审查项）。

**Out of Scope**:

- ⛔ 端到端协同示例 V25-16~18（→ `cpptlm-tlm-unit-e2e-scenarios`）。
- ⛔ 不重复实现前四 change 基础设施；前置缺口按路由处理。
- ⛔ 不引入非零 latency/背压/retry/timing/生产 watchdog；不新增 JSON 端口声明/平行端口族；不改内部 ChStream tick 语义；不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh`。

## Capabilities

- 五类典型逻辑模块可编译参考实现 + L0→L3 阶梯可机判通过。
- 逐字段断言 + 变异验证 + 负例覆盖。

## Impact

- **实现**：`examples/tlm_unit_modules/`（header-only 参考实现）；`test/test_tlm_unit_typical_modules*.cc`；CMake 显式源；如需 `configs/` 同步注册/验证闸；文档指针。
- **零回归面**：按 split §3 共享门禁（含 `[tlm_unit]` 全绿、`--list-types --json` 快照 diff 为空、4 冻结头/23 ABI/`tlm_unit_codec.hh` 文件级零 diff）。
- **风险/回滚**：单 change 可 revert（参考实现 + 测试）；依赖前四 change，串行合并。

## Acceptance

- [ ] **AC-1（V25-1/V25-11）**：通用子类 + 内部 ChStream/Bundle 往返；透传与变换均覆盖 + 无 ChStream 正控；逐字段+变异；Bundle 不越壳；零泄漏。
- [ ] **AC-2（V25-12）**：splitter 与 merger 均实现；无串扰/冲突 fail-loud/回正确来源。
- [ ] **AC-3（V25-13）**：N≥2↔M≥2；路由+仲裁；乱序逐 handle `cmd`+payload；watchdog。
- [ ] **AC-4（V25-14）**：tick 状态机+自发事务；节奏/有限停止/并发断言；账本收口/复位；寄存器类无自发正控。
- [ ] **AC-5（V25-15）**：2~3 层；蓝图与多实例均覆盖；递归别名；独立 `do_reset`；负例。
- [ ] **AC-6（交付/变异）**：`examples/tlm_unit_modules/` 编进测试目标；`--list-types` 快照 diff 为空；CMake 显式源；configs 对账（如需）；变异机制按 split §4.6。
- [ ] **AC-7（零回归/冻结面）**：split §3 全项；不修改前四 change 基础设施实现（薄 glue 说明）。
