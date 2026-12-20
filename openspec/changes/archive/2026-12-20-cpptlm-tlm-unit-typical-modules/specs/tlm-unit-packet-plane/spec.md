## ADDED Requirements

### Requirement: tlm-unit-typical-modules

TlmUnit 典型逻辑模块参考实现（L0~L3） SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: TYPICAL-MODULES-01 —— WHEN 以自定义 TlmUnit 参考实现构建透传/变换（L0）、分流/汇合（L1）、仲裁/交叉开关与有状态自发事务（

- **WHEN** 以自定义 TlmUnit 参考实现构建透传/变换（L0）、分流/汇合（L1）、仲裁/交叉开关与有状态自发事务（L2）
- **THEN** 各自正负例与逐字段断言通过，多路无串扰、冲突 fail-loud、自发事务账本回收基线

#### Scenario: TYPICAL-MODULES-02 —— WHEN 构建 2~3 层层次化多 bank 系统（蓝图与同类多实例均覆盖）

- **WHEN** 构建 2~3 层层次化多 bank 系统（蓝图与同类多实例均覆盖）
- **THEN** 各 bank 独立、每 bank 独立 do_reset、环/别名负例硬错误、参考实现可编译且不注册生产注册表
