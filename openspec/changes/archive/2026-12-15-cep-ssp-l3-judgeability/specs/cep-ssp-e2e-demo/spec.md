## MODIFIED Requirements

### Requirement: cep-ssp-e2e-demo

CEP SHALL 提供**一条命令**的端到端示例：从 SSP 声明 + 模板生成拓扑 → 洞检 → **仿真器**跑 → 装配 4 件套 → 断言，并留下**零写盘复查**（`--verify-committed`）与**scratch 重放**（`--reproduce`）两个模式。该能力只证「拓扑级通路活性 + 声明面完整」（档 0），⛔ SHALL NOT 被读成协议语义 / 时序 / 兼容性已验证。

#### Scenario: 一条命令产出可复查证据

- **WHEN** 在仓根执行 `bash scripts/cep/ssp_e2e_run.sh --run`
- **THEN** SHALL 依次完成生成、洞检、仿真、4 件套装配与断言
- **AND** SHALL 在 `experimental/run-<date>-ssp-e2e/` 内产出 `simulation_config.json` + `metrics.json`（由仿真器写）+ `trace.h5` + `report.html`（由脚本补）
- **AND** 断言全绿时 SHALL 以 0 退出

#### Scenario: 能力边界不被越读

- **WHEN** 审视本能力的任何产物或文档
- **THEN** `verification_scope` SHALL 与「本 run 是否有 participating SSP 引擎」一致：**无** ⇒ 逐字明示「运行期无 SSP 消费者」；**有** ⇒ 明示「SSP 在运行期被消费（档 0）」且 ⛔ SHALL NOT 含「运行期无 SSP 消费者」
- **AND** 两种形态 SHALL 均明示「tick 数非模型测得延迟」「⛔ 不承诺语义」
- **AND** ⛔ SHALL NOT 出现「协议语义已验证 / 时序已建 / 支持任意协议 / 闭合了仿真回环」的表述
