# cep-ssp-e2e-demo Specification

## Purpose

为用户声明（或内置）的协议**拓扑**提供一条可复跑、可复查的端到端载体：从 **SSP 声明 + 模板**生成拓扑 →
**声明面全域洞检** → 由**仿真器**跑出实验两件（`metrics.json` + `simulation_config.json`）→ 装配
**4 件套** → 断言；并留下**零写盘复查**（`--verify-committed`）与**scratch 重放**（`--reproduce`）两条命令。

⚠️ **证据档位固定为「档 0（拓扑级 E2E 装置）」** —— 只证「拓扑级通路活性（tick 数 + 协议路径**双向**
消息计数）+ 声明面完整」；⛔ 不证协议语义 / 时序 / 兼容性。SSP 只在**生成期**起作用，
**运行期零消费者**（`verification_scope` 逐字携带该限定语）。

## Requirements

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

### Requirement: cep-ssp-e2e-generator-write-scope

拓扑生成器 SHALL 把 `params.ssp_id` / `params.event_map_ref` 的写面限制为模板**显式声明**的模块集合：未声明 ⇒ 一个模块都不写。provenance SHALL 同时记录「声明」与「事实」（`applied` + `targets`），使「声明非空 ⇔ 已应用 ∧ targets == 声明集」可机判。生成器 SHALL 对非法声明与模板未知键给出固定红因码。

#### Scenario: 声明模块有值、非声明模块无键

- **WHEN** 模板声明 `ssp_capable_modules: ["ep0","ep1"]`
- **THEN** 生成物的 `ep0` / `ep1` 的 `params` SHALL 含 `ssp_id` 与 `event_map_ref`
- **AND** 其余模块的 `params` ⛔ SHALL NOT 含这两个键

#### Scenario: 未声明则零写入

- **WHEN** 模板未声明 `ssp_capable_modules`
- **THEN** 生成物中两键出现次数 SHALL 为 0
- **AND** provenance 的 `applied` SHALL 为 `false` 且 `targets` 为空数组

#### Scenario: 非法声明与未知键按签名红

- **WHEN** `ssp_capable_modules` 非数组 / 含重名 / 含骨架外模块
- **THEN** 生成器 SHALL 以 `[GEN-07]` 红
- **WHEN** 模板顶层出现未知键（含拼错的 `ssp_capable_module`）
- **THEN** 生成器 SHALL 以 `[GEN-08]` 红

### Requirement: cep-ssp-e2e-simulator-artifacts

仿真器 SHALL 能在 `--experiment-dir <dir>` 下自行产出实验两件（`simulation_config.json` + `metrics.json`），且该产出路径 ⛔ SHALL NOT 依赖测试框架。指标SHALL 保持「实测 / 未测量」在数据层可分：13 必纳项 SHALL 为 `not-collected` 并给出逐项原因，`_measured` SHALL 恰为 `["total_cycles", "protocol_path_msgs"]`。

#### Scenario: 仿真器落两件且测试框架零参与

- **WHEN** 执行 `cpptlm_sim <topology.json> --cycles N --experiment-dir <dir>`
- **THEN** `<dir>` 内 SHALL 出现 `simulation_config.json` 与 `metrics.json`
- **AND** 产出 SHALL 由仿真器进程完成（⛔ 不经 Catch2 用例）

#### Scenario: 未测量项不写成裸 0

- **WHEN** 读取 `metrics.json`
- **THEN** 13 必纳 metric 中除 `total_cycles`（**实测** = tick 数）外 SHALL 全为 `"not-collected"`
- **AND** `_not_collected` SHALL 为那 12 项各给出原因，且 SHALL NOT 含 `total_cycles`
- **AND** `_measured` SHALL 恰含 `total_cycles` 与 `protocol_path_msgs`

### Requirement: cep-ssp-e2e-protocol-path-count

本能力 SHALL 用**消息级**计数承载协议路径活性：`protocol_path_msgs` = 应答侧消费的请求数 + 发起侧收到的完成数，⛔ SHALL NOT 用 flit 计数冒充，⛔ SHALL NOT 与「完成事务总数」互换。两个方向 SHALL 各自被断言大于 0。

#### Scenario: 双向计数各自成立

- **WHEN** 一次闭环 run 结束
- **THEN** 应答侧消费的请求数 SHALL `> 0`
- **AND** 发起侧收到的完成数 SHALL `> 0`
- **AND** 分向两个值 SHALL 落在 `observation_keys.protocol_path_msgs_by_direction`

#### Scenario: 完成回程断开时不假绿

- **WHEN** 拓扑配置为不回完成（`emit_completions: false`）
- **THEN** 双向断言 SHALL 以「完成方向 = 0」失败
- **AND** ⛔ SHALL NOT 仅凭加总 `> 0` 判绿

### Requirement: cep-ssp-e2e-hole-check

本能力 SHALL 对 SSP 声明做**全域静态**洞检：`states × events` 每一格都独立解释一次，`checked_cells == declared_cells > 0` 且无洞命中时方可产出实验。洞命中 / 声明不可解析 / 参数误用 SHALL 各有固定红因码。

#### Scenario: 全域无洞

- **WHEN** 对全格有定义的 3 态 SSP 执行洞检
- **THEN** `checked_cells` SHALL 等于 `declared_cells`（`= states × events`）且 `> 0`
- **AND** 洞命中集合 SHALL 为空

#### Scenario: 人为造洞必红且按签名

- **WHEN** 在临时副本中把某格改为 `null` 后执行洞检
- **THEN** 命令 SHALL 以非零退出
- **AND** 输出 SHALL 含 `SSPE2E-01`

### Requirement: cep-ssp-e2e-user-defined-instance

本能力的示例拓扑 SHALL 携带一个**用户自定义**协议实例（`family: user-defined` + `protocol_version: user:<ssp-id>` + 非空 `adapter`，其 SSP 自述 `source: user_defined`），并 SHALL 经装配闸判为 PASS；⛔ SHALL NOT 以 `SKIP` 或仅看退出码充当判据。

#### Scenario: 用户自定义实例装配通过

- **WHEN** 运行装配闸（离线 CLI 或装配路径）
- **THEN** 输出 SHALL 含 `[IAG] PASS — mounted=`
- **AND** 该实例的四要素（family / protocol_version / adapter / SSP `source`）SHALL 一致

#### Scenario: 两类不一致按签名红

- **WHEN** 实例 `family` 为 `user-defined` 而 `protocol_version` 非 `user:<id>`
- **THEN** 输出 SHALL 含 `[IAG-09]`
- **WHEN** 该实例绑定的 SSP 缺 `source: user_defined`
- **THEN** 输出 SHALL 含 `[IAG-10]`
