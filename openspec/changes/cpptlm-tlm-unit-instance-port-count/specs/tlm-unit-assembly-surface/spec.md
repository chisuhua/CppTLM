## ADDED Requirements

### Requirement: tlm-unit-instance-port-count

壳内同构多端口 ChStream 叶子 SHALL 支持实例级端口收缩：`params.port_count = K`（整数，`1 <= K <= MAX_N`）时只创建并绑定前 K 组 ChStream 端口；缺省等价于 `K = MAX_N`。多端口类型命名后缀按 `MAX_N > 1` 决定（`K=1` 仍 `[0]`）。越界/非整数/不支持类型 ⇒ 装配期 fail-loud。首期支持类型：`CrossbarTLM` · `CoherentXBarTLM` · `ArbiterTLM2` · `ArbiterTLM4` · `RouterTLM`；其叶子 tick/驱动循环 SHALL 使用 `active_port_count()`。`TlmUnit` 外部 Packet 端口 SHALL NOT 受影响。`K < MAX_N` 仅装配期 WARN；运行期未激活端口流量 SHALL fail-loud。

#### Scenario: PORT-COUNT-01 —— 收缩正例 / 默认等价 / K=1 命名

- **WHEN** 首期支持类型实例配置 `params.port_count = K`（`1 <= K < MAX_N`），或省略 `port_count`，或 `K = 1`
- **THEN** SHALL 仅创建/绑定前 K 组端口且 `active_port_count() == K`；省略时 K = MAX_N 且行为与现状等价；K=1 仍使用 `[0]` 命名后缀
- **AND** 引用未激活索引（`idx >= K`）的连接 SHALL 在装配期 fail-loud

#### Scenario: PORT-COUNT-02 —— 越界与非法值 fail-loud

- **WHEN** `params.port_count` 为 `0`、负数、非整数或 `> MAX_N`（如 CrossbarTLM `5`、RouterTLM `6`）
- **THEN** 装配 SHALL fail-loud，错误消息 SHALL 含实例名、`port_count` 与合法边界/MAX_N

#### Scenario: PORT-COUNT-03 —— 不支持类型写 port_count fail-loud

- **WHEN** `DualPortStreamAdapter` 类型（如 `NICTLM`）、单端口类型或未声明支持的多端口类型配置 `params.port_count`
- **THEN** 装配 SHALL fail-loud（⛔ 不得静默忽略或静默忽略键）

#### Scenario: PORT-COUNT-04 —— 装配期 WARN 与运行期未激活端口 fail-loud

- **WHEN** `K < MAX_N`，或运行期有流量/调用到达未激活端口索引（`port_idx >= active_port_count()`）
- **THEN** 装配期 SHALL 产生可观测的 WARN（不失败）；运行期未激活端口到达流量 SHALL fail-loud（异常含模块/端口/active/MAX，⛔ 不得静默丢包）
