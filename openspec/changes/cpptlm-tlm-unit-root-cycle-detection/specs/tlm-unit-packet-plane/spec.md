## ADDED Requirements

### Requirement: tlm-unit-root-cycle-detection

TlmUnit 端口粒度根级全树环检测 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: ROOT-CYCLE-01 —— WHEN 跨层 TlmUnit 连接或已登记 C++ 逻辑转发边在 Long/Response 子图闭合成环；或合法多跳

- **WHEN** 跨层 TlmUnit 连接或已登记 C++ 逻辑转发边在 Long/Response 子图闭合成环；或合法多跳转发链
- **THEN** 跨层环/真自环硬错误（两桶分别报 witness，含完整跨层端口路径）；合法转发链与独立多通道不误拒

#### Scenario: ROOT-CYCLE-02 —— WHEN 同一 factory 二次 instantiateAll 或装配中途失败

- **WHEN** 同一 factory 二次 instantiateAll 或装配中途失败
- **THEN** AssemblyContext 端口粒度边按 (owner, generation) 归属并在入口/失败时按代清理，不产生上一代残留边假阳性
