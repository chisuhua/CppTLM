## ADDED Requirements

### Requirement: tlm-unit-e2e-scenarios

TlmUnit 端到端协同示例与横向门禁 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: E2E-SCENARIOS-01 —— WHEN 读写事务发生模块 -> 透传 -> 内存接收模块组成最小链，或组成多入口并发读写拓扑

- **WHEN** 读写事务发生模块 -> 透传 -> 内存接收模块组成最小链，或组成多入口并发读写拓扑
- **THEN** 先写后读逐字段逐项断言通过，同 tick 重入与乱序响应按 handle 回正确来源、互不串扰、冲突 fail-loud、账本/池回基线

#### Scenario: E2E-SCENARIOS-02 —— WHEN 层次化多 bank 端到端系统与全量横向门禁（V25-9/V25-10）

- **WHEN** 层次化多 bank 端到端系统与全量横向门禁（V25-9/V25-10）
- **THEN** 跨层读写正确、bank 独立、Bundle 不越壳、latency!=0 硬错误、冻结面/23 ABI/tlm_unit_codec.hh 零 diff、--list-types 快照一致
