## ADDED Requirements

### Requirement: tlm-unit-general-resolver

TlmUnit 通用端口契约与唯一递归端点解析器 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: RESOLVER-01 —— WHEN TlmUnit 声明多个 Initiator/Target 端口并显式声明 canonical 或 legac

- **WHEN** TlmUnit 声明多个 Initiator/Target 端口并显式声明 canonical 或 legacy 连接模式（仅 Initiator 单端）
- **THEN** JSON connections 按 inst.port 装配成功；未声明模式/双标/角色写反硬错误；非 TlmUnit 既有数字索引（如 xbar.0）与 WARN+continue 零回归

#### Scenario: RESOLVER-02 —— WHEN 2~3 层 TlmUnit 嵌套并通过全路径或 outputs/inputs 递归别名连接，或路径非法（缺失/

- **WHEN** 2~3 层 TlmUnit 嵌套并通过全路径或 outputs/inputs 递归别名连接，或路径非法（缺失/含点/别名循环/超深度）
- **THEN** 合法路径与别名解析到最终 TlmUnitPacketPort 成功连接；非法路径硬错误并输出完整路径与最小字段集
