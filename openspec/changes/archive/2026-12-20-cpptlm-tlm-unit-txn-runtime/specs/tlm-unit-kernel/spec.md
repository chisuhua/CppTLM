## ADDED Requirements

### Requirement: tlm-unit-txn-runtime

TlmUnit 事务运行时（本地表/入口守卫/四角色账本/自发/多 outstanding/确定性） SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: TXN-RUNTIME-01 —— WHEN 转发方/终端收到 Late/Unknown/handle==0 请求，或 ingress 域入口收到 hand

- **WHEN** 转发方/终端收到 Late/Unknown/handle==0 请求，或 ingress 域入口收到 handle==0 请求，或同 handle 多入口冲突
- **THEN** 守卫只读：Late 排空不建账、Unknown 与角色 3/4 handle==0 fail-loud、ingress 自动分配登记；冲突预检先于 decode_external_request 且不污染账本

#### Scenario: TXN-RUNTIME-02 —— WHEN 单元自发事务、多 outstanding 乱序响应、复位/错误清理或 tick 遍历子模块

- **WHEN** 单元自发事务、多 outstanding 乱序响应、复位/错误清理或 tick 遍历子模块
- **THEN** 默认根身份与完成归属正确、账本与池回收基线；重复响应以本地墓碑 fail-loud、迟到响应排空不抛；tick 按实例名稳定顺序
