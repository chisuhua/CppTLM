## REMOVED Requirements

### Requirement: tlm-unit-poc-judgement-set

> **REMOVED reason**: PoC 形态随 2026-12-23 `cpptlm-tlm-unit-retire-poc` 退役（`include/poc/` + `src/poc/` + 2 个 PoC 测试文件删除）。判据集中仍属通用契约的条款已由 `openspec/specs/tlm-unit-kernel/spec.md`（TUK-04/TUK-05/方向/出向响应/通道分槽回声）与 `openspec/specs/tlm-unit-port-consolidation/spec.md` 承载；P 编号判据清单/标签/对账账本为 PoC 专属形态，随 PoC 删除。

### Requirement: tlm-unit-poc-real-chstream-transport

> **REMOVED reason**: PoC 形态退役。ChStream 边界的 8 字段身份/extension 不存活语义由 `ADR-X.20` D2/F-3/F-4 记录，并由迁移后的 `test/test_tlm_unit_kernel.cc` 用例（Bundle 序列化往返 8 字段逐位相等 + ChStream 适配器跳后 payload extension 不存活）继续断言。

### Requirement: tlm-unit-poc-direction-contract

> **REMOVED reason**: PoC 形态退役。方向/出向响应打标/cmd 保留/非事务类型包/校验序等条款已在 `openspec/specs/tlm-unit-kernel/spec.md`（`tlm-unit-boundary-fail-loud` 及其 Scenario）继续生效；本 capability 内为重复表述。

### Requirement: tlm-unit-poc-channel-slot-state-machine

> **REMOVED reason**: PoC 形态退役。`ShellOutstanding` 双槽分槽 / 回声驱动选腿 / 回声 0 双槽歧义 fail-loud 已在 `openspec/specs/tlm-unit-kernel/spec.md`（TUK-05 等）继续生效；20 例事件×通道×状态组合穷举由迁移用例 `test/test_tlm_unit_kernel.cc` 的 `ShellOutstanding` 用例继续覆盖。

### Requirement: tlm-unit-poc-liveness-and-selfproof

> **REMOVED reason**: PoC 形态退役（`PocTlmUnit` 看门狗 / `PocMemoryLeaf` 只读 backing 变异属 PoC fixture 私有项；`ADR-X.25` D25-6 明确 v1 不做生产 watchdog，标准面以有界测试循环承担）。

### Requirement: tlm-unit-poc-form-coverage

> **REMOVED reason**: PoC 形态退役（形态 A/B/C 与多入一出探索性取证针对旧 PoC 拓扑；`ADR-X.25` D25-3 已允许任意多入向，标准设计覆盖由 `examples/tlm_unit_modules/` + `test/test_tlm_unit_typical_modules.cc` 承接）。

### Requirement: tlm-unit-poc-isolation-and-retirement

> **REMOVED reason**: PoC 退役实施本身（`include/poc/` + `src/poc/` + `cpptlm_poc` target + 2 个 PoC 测试文件 + 28 条 ctest 删除）。原「退役不得以删除文件实现」条款适用于 PoC 存续期；退役由 `openspec/changes/cpptlm-tlm-unit-retire-poc`（`retire_capabilities: true`）显式裁决并记录。

### Requirement: tlm-unit-poc-verification-ledger

> **REMOVED reason**: PoC 形态退役（Scenario→证据映射 / `ctest -R tlm_unit_poc` 命中数 / VERDICT 载体 / 变异 fixture 清单均为 PoC 专属账本；通用判据与守卫已迁移到标准测试（见 `cpptlm-tlm-unit-retire-poc` design §3））。
