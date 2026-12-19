## ADDED Requirements

### Requirement: tlm-unit-general-resolver

TlmUnit 通用端口契约与唯一递归端点解析器 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: RESOLVER-01 —— WHEN TlmUnit 声明多个 Initiator/Target 端口并显式声明 canonical 或 legac

- **WHEN** TlmUnit 声明多个 Initiator/Target 端口并显式声明 canonical 或 legacy 连接模式（仅 Initiator 单端）
- **THEN** JSON connections 按 inst.port 装配成功；未声明模式/双标/角色写反硬错误；非 TlmUnit 既有数字索引（如 xbar.0）与 WARN+continue 零回归

#### Scenario: RESOLVER-02 —— WHEN 2~3 层 TlmUnit 嵌套并通过全路径或 outputs/inputs 递归别名连接，或路径非法（缺失/

- **WHEN** 2~3 层 TlmUnit 嵌套并通过全路径或 outputs/inputs 递归别名连接，或路径非法（缺失/含点/别名循环/超深度）
- **THEN** 合法路径与别名解析到最终 TlmUnitPacketPort 成功连接；非法路径硬错误并输出完整路径与最小字段集

## MODIFIED Requirements

### Requirement: tlm-unit-exposed-packet-routing

端口声明 SHALL 为类型级 C++ 声明 + `mirrorExisting{Downstream,Upstream}Port` 注册；⛔ SHALL NOT 用 `add{Up,Down}streamPort` 新建端口、⛔ SHALL NOT 新增 `packet_ports` JSON 键。Step 7c SHALL 对 `TlmUnit` 端点分流：宿主 exposed 子 `TlmUnit` 端口、双 exposed 子 `TlmUnit` 互连 SHALL 走 Packet 接线，且分流 SHALL 先于 Step 7c 硬错误 ④/⑤。TlmUnit Packet 平面的端点解析（含 `outputs`/`inputs` 递归别名）SHALL 由唯一递归端点解析器支持任意深度，解析深度上限 SHALL 为固定常数（当前 `kMaxTlmResolveDepth = 32`），超限 SHALL 为硬错误且消息 SHALL 含「深度上限」；非 TlmUnit 既有 exposed 引用深度上限（单层）SHALL 保持不变，超限 SHALL 为硬错误且消息 SHALL 含「层数上限」。

#### Scenario: PPR-11 —— exposed ↔ exposed 成功

- **WHEN** `hostA.ext ↔ hostB.ext`（两侧均为声明过的 exposed 标签，均指向子 `TlmUnit` 端口）
- **THEN** 装配 SHALL 成功（不落四后缀 / 顶层对端规则、不触发硬错误⑤）

#### Scenario: PPR-12 —— 超出层数上限显式拒绝

- **WHEN** ① 非 TlmUnit 既有 exposed 引用深度超过单层上限；或 ② TlmUnit Packet 平面递归解析/别名深度超过固定常数上限
- **THEN** ① 装配 SHALL 硬错误，且 stderr SHALL 含「层数上限」字样；② 装配 SHALL 硬错误，且 stderr SHALL 含「深度上限」字样
- **AND** ⛔ SHALL NOT 静默按单层解释；TlmUnit Packet 平面内 2~3 层全路径与递归别名合法解析并成功接线，非 TlmUnit 端点 `WARN+continue`/wildcard 零回归
