# cep-ssp-runtime Specification

## Purpose

用户自定义稳定态协议（SSP）的**运行时**契约（批 2 `cep-ssp-batch2`）：把批 1 交付的「**能声明**」
接到「**能运行 + 能实验**」—— ⑦ functional-only 解释器（状态迁移 + perm 投影 · ⛔ **零时序**）
+ ⑩ `ADR-CEP-06` 的实验 4 件套与 `ADR-CEP-14` C1~C10 的实例化面。

**架构依据**：`ADR-CEP-24` 决策 6（交付终点）/ 2.3（只保形态 + 引用闭环）/ 6.1（洞命中 ⇒ 违例计数 + 不可判）·
`ADR-CEP-06`（4 件套）· `ADR-CEP-14`（C1~C10）· `ADR-CEP-20` 决策 6（证据档位声明）· `INV-CEP-05-IC1`（瞬态态零泄漏）。

### 诚实边界（⛔ 必须随引用重复）

1. **⛔ 零时序**：解释器**不产出**任何时长 / 延迟 / hop 数 ⇒ 时序面属 S2（`ADR-CEP-25` 待起草）。
2. **⛔ 不承诺语义**：本 spec 只覆盖「形态 + 引用闭环」；活性 / 无死锁 / 一致性 / 兼容性 **均未**覆盖。
3. ⛔ 本 spec 的能力 SHALL NOT 被表述为「协议语义已真实链路验证」（`ADR-CEP-20` 决策 6 的档位纪律）。
4. **洞命中**是**可观测结果**（违例计数 + 该次实验判「不可判」），⛔ **不是**错误路径。

## Requirements

### Requirement: cep-ssp-interpreter

CEP SHALL 为用户自定义的 SSP 声明面提供 **functional-only 解释器**：把声明表跑成**状态迁移 + perm 投影**，⛔ **零时序**（不含 hop / 消息级延迟 / 链路时延）。

#### Scenario: 声明表 → 状态迁移 + perm 投影（零时序）

- **WHEN** 解释器读 SSP 声明面（**合并后**文档：`configs/cep/{std,user}/*.json`）的某条 SSP 并对其事件序列求值
- **THEN** 每步 SHALL 产出该 SSP 声明的**目标状态**与**状态投影**（per `transition` 的 `basis` 语义）
- **AND** 每步 SHALL 产出该步的 **perm 投影**（4 值锁 `none` / `read` / `unique` / `writeback` · `CEN-Ib11`）
- **AND** ⛔ 解释器 SHALL **不**产出任何**时长 / 延迟 / hop 数**（⛔ 时序面属 S2 `ADR-CEP-25` · ⛔ 本档**不得**被表述为「协议语义已真实链路验证」）

#### Scenario: 洞命中 ⇒ 显式违例计数 + 该次实验判「不可判」

- **WHEN** 解释器求值时事件的**目标状态**落在声明表的 `0xFF` 空洞（运行期事件落洞）
- **THEN** 解释器 SHALL **显式计数**该次违例（⛔ **不得**静默跳过 · ⛔ **不得** panic）
- **AND** 承载该次运行的实验 SHALL 判「**不可判**」（⛔ 不得把该次实验记为「一致」或「通过」）
- **AND** ⛔ 「不可判 / 不空转」SHALL NOT 被表述为「已覆盖 / 已证明」

#### Scenario: 瞬态态零泄漏到 Stub 面

- **WHEN** 解释器求值过程中持有瞬态态 / 协议私有状态
- **THEN** 该状态 SHALL **只**住在插件内部（`INV-CEP-05-IC1` 回归）
- **AND** ⛔ 该状态 SHALL NOT 出现在 Stub 暴露面（⛔ 不泄漏到 `perm` / 状态投影 / 任何对外可见字段）

### Requirement: cep-ssp-experiment

用户自定义协议 SHALL 能产出 `ADR-CEP-06` 的**实验 4 件套**，且其证据**声明档位**。

#### Scenario: 4 件套在 SSP 协议上齐备

- **WHEN** 对一条用户自定义 SSP 协议跑 `ADR-CEP-06` 的实验流程
- **THEN** SHALL 产出 `simulation_config.json` + `trace.h5` + `metrics.json` + `report.html` **四件齐备**
- **AND** 四件 SHALL 描述**同一次**运行（⛔ 不得跨运行拼接）

#### Scenario: 实验证据 SHALL 声明档位

- **WHEN** 产出该次实验的证据
- **THEN** 证据 SHALL 显式声明 `verification_mode` + `verification_scope`（`ADR-CEP-20` 决策 6）
- **AND** ⛔ **档 0**（仅形态 / 引用闭环）的活性证据 SHALL **不得**冒充满档
- **AND** ⛔ **跨档聚合** SHALL 被禁止（不同档的观测 SHALL NOT 合并为单一结论）

#### Scenario: SSP 协议 SHALL 过合同测试体系

- **WHEN** 校验一条用户自定义 SSP 协议的可验证性
- **THEN** 它 SHALL 满足 `ADR-CEP-14` 的 **C1~C10** 合同测试体系（per Stub 可验证性合同）
- **AND** ⛔ 「形态 + 引用闭环」的通过 SHALL NOT 被表述为「语义已验证」（活性 / 无死锁 / 一致性 / 兼容性 **均未**由本档覆盖）

### Requirement: cep-ssp-runtime-l3-consumption

用户自定义 SSP 声明 SHALL 在**生产装配路径**上被真实消费：装配方 SHALL 依据引擎的 `params.ssp_id` 与桥实例 `protocol_version` 的 `user:<ssp-id>` 解析结果，注入 SSP 声明面与事件映射；注入失败 SHALL fail-closed（固定红因签名）并判红。⛔ 注入作用域 SHALL 限定为 **user-defined** 实例 ⇒ 既有 6 协议与 repo-derived SSP 零行为变更。

#### Scenario: 生产接线：user-defined SSP 实例被真实消费

- **WHEN** 装配一条绑定 user-defined SSP 实例的拓扑，其中引擎的 `params.ssp_id` 与该实例的 `user:<ssp-id>` 一致，且 `event_map_ref` 指向的映射文件已登记该 `ssp_id`
- **THEN** 装配方 SHALL 调用 `set_ssp_tables()` 完成注入且引擎 `ready()` 为真；SHALL NOT 出现「参数被静默忽略而配置仍为绿」的状态

### Requirement: cep-ssp-runtime-l3-exit-classes

运行期出口 SHALL 在数据层**逐类可分**：未注入 / 整条 flow 未声明 / 空事件序列 / 不在 L3 作用域，四类各有独立计数且两两不重合。⛔ 洞命中 SHALL 是**唯一**违例族；⛔ 静态不可达分支 SHALL NOT 配族计数。

#### Scenario: 四类出口逐类可分

- **WHEN** 分别构造未注入、flow 未声明、空事件序列、不在作用域四种情形
- **THEN** 四类计数 SHALL 分别递增且互不混淆；洞命中计数 SHALL 与其它计数分属不同族

### Requirement: cep-ssp-runtime-judgeability

SSP 生产 run 的产物 SHALL 携带 **run 级** `judgeability`（值域恰 `{"judged","undecidable"}`）与三个 SSP 判别子（`ssp_id` / `ssp_violations` / `ssp_judgeable`）；四键 SHALL **仅在** run 内存在 participating SSP 引擎时写。`judgeability == "undecidable"` SHALL 等价于「本 run 的 SSP 观测不全落在模型已定义空间」（洞命中 ∨ 整条 flow 未声明），且 ⛔ SHALL NOT 被读成「一致性安全已证」。

#### Scenario: 判据可机判：产物层

- **WHEN** 一条注入成立且驱动的 L3 run，分别构造无洞 / 洞命中 / flow 未声明
- **THEN** 四键齐备且 `judgeability` 与引擎计数一致
- **AND** 洞命中 ⇒ `ssp_violations > 0` ∧ `ssp_judgeable == false`
- **AND** 仅 flow 未声明 ⇒ `judgeability == "undecidable"` 而 `ssp_violations == 0`（⛔ 不得判红）
