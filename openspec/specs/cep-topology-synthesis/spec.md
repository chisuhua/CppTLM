# cep-topology-synthesis Specification

## Purpose

让「**协议声明（SSP）**」能产出**可运行的拓扑**：以「SSP × 拓扑模板」为输入，确定性地合成具体拓扑 JSON（bridge 绑定 + 协议相关字段填充）并提供一个由 SSP 表驱动的通用协议引擎，从而把「声明了一个协议」与「跑起来一个仿真」之间的链路补上前半段。本能力只覆盖**形态与引用闭环**（⛔ 零时序 / ⛔ 零瞬态态生成），且 ⛔ 不声称可替代既有的手写协议引擎（出站响应策略不可由声明面表达）。

## Requirements

### Requirement: cep-topology-synthesis

CEP SHALL 提供**一个通用协议引擎**（非模板 `N=2` 外壳，实现 `ProtocolEngineBase` 的全部 10 条纯虚），其状态迁移与 perm 投影 SHALL 由 SSP 声明表驱动（`ssp_interpreter` 为状态语义的**唯一实现**，⛔ 禁双实现）；引擎 SHALL 以**注入式** API 接收声明（⛔ 引擎不读文件，per 既有纪律 `tilelink_protocol_engine.hh:37`）；状态 SHALL **按地址**维护，缺省态 = SSP 的 `states[0]`。

#### Scenario: 引擎由 SSP 表驱动（判别力）

- **WHEN** 用两份**只差一格**的 SSP 文档（内存内构造，⛔ 不改冻结的 `configs/cep/std/`）驱动同一事件序列
- **THEN** 目标态 SHALL **不同**
- **AND** 同一文档两次解释的 `target_state` 与 `perm` SHALL **完全相同**

#### Scenario: 10 条纯虚与两类流的可判形态

- **WHEN** 编译与运行引擎
- **THEN** `static_assert(!std::is_abstract_v<SspDrivenProtocolEngine>)` SHALL 成立
- **AND** 5 条**非**激活流被调用后 SHALL 有**独立计数器**递增且**任何地址的状态不变**
- **AND** 5 条**激活流** SHALL 各有至少一条「状态按 `event_map` 变化」的断言

#### Scenario: 洞命中不静默

- **WHEN** 事件落在 SSP 的空洞格
- **THEN** 违例计数 SHALL 递增，**该地址状态 SHALL 保持**，且事件序列 SHALL 继续
- **AND** ⛔ SHALL NOT panic、⛔ SHALL NOT 静默跳过

#### Scenario: 声明异常 fail-closed（无运行期静默）

- **WHEN** 注入的声明或映射非法
- **THEN** 校验入口 SHALL 判定失败并使 `ready()` 为假（⛔ 不得留到运行期静默降级）

### Requirement: cep-ssp-event-map

事件映射 SHALL 为**独立声明源**（`include/tlm_legacy/cep/ssp_event_maps.json` + 同名 schema，`ssp_id` 为键），⛔ **不得**落入 `protocol_instances.json`（ArchForge 派生副本，逐字段严格相等）；其键集 SHALL **等于该流的载荷域全组合**（⛔ 无通配符、⛔ 无优先级、⛔ 无默认分支），值 SHALL ∈ {事件名, 事件名数组, 空数组}。

#### Scenario: 键集等于载荷域（纯数据，不是 DSL）

- **WHEN** 校验 `event_map` 的键集
- **THEN** `request`/`completion` SHALL 恰 4 键（`perm` 含 `none`）· `snoop` SHALL 恰 3 键 · `snoop_resp` SHALL 恰 **20** 键（`hit`2 × `dirty`2 × `line_state`5）· `writeback` SHALL 恰 2 键
- **AND** 键集不足或含通配符/默认分支 ⇒ SHALL 红（`[SSPENG-01]`）

#### Scenario: 引用闭环与 flow 一致

- **WHEN** 映射引用了 SSP 中不存在的事件、或事件自带 `flow` 与所在 flow 不符
- **THEN** SHALL 红（`[SSPENG-03]` / `[SSPENG-05]`）
- **AND** 出现未登记的 `ssp_id` ⇒ SHALL 红（`[SSPENG-04]`）

#### Scenario: 私有事件必映射；权限转移不要求

- **WHEN** SSP 含私有事件（`anchor` 为空）
- **THEN** 该事件 SHALL 被显式引用，缺失 ⇒ SHALL 红（`[SSPENG-02]`）
- **AND** `Cap` / `Grow` / `Prune` / `Report` SHALL ⛔ 不要求出现（由 perm 投影承担）

### Requirement: cep-topology-template

拓扑模板 SHALL 含 `skeleton` / `protocol_slots` / `fillable` 三块；`fillable` SHALL 是**行为判据**：其键集 SHALL **等于**生成器的写操作集合，且**删除任一条目后该字段的生成 SHALL 失败**。

#### Scenario: 双向相等与越权拒绝

- **WHEN** 模板要求填充 `fillable` 之外的字段
- **THEN** 生成器 SHALL 以固定码拒绝（`[GEN-04]`）
- **AND** 从 `fillable` 删一条 ⇒ 该字段生成 SHALL 失败（⛔ `fillable` 不得退化为自证字段）
- **AND** `fillable` 为空对象 ⇒ SHALL 红（`[GEN-05]`）

### Requirement: cep-topology-generator

生成器 SHALL 以 `SSP × 模板 → 拓扑 JSON` 产出，且（a）**幂等**（同输入两次字节相同）·（b）**fail-closed**（缺块 `[GEN-01]` / 未声明 SSP `[GEN-02]` / 未声明实例 `[GEN-03]` / 非法来源 `[GEN-05]` / `--check` 失败（输出或其 provenance 缺失 / 内容不一致）`[GEN-06]`）·（c）**原子写** ·（d）**provenance 旁挂**（`<out>.provenance.json`，键集 == 写操作集合）。

#### Scenario: 幂等是必要不充分；`--check` 零写

- **WHEN** 用同一输入生成两次
- **THEN** 两次输出 SHALL 字节相同
- **AND** 换用另一份 SSP ⇒ SSP 来源字段 SHALL **必然变化**
- **AND** `--check` SHALL 只读内存比对、**零写盘**

#### Scenario: 生成物落顶层并受 IAG 校验

- **WHEN** 生成器产出拓扑 JSON
- **THEN** 该 JSON SHALL 落在 `configs/cep_<name>.json` **顶层**并登记 `CPPTLM_CEP_VALIDATION_CONFIGS`
- **AND** SHALL 通过装配闸 `[IAG-01]~[IAG-10]` 与 `config_type_registration_check`

### Requirement: cep-topology-synthesis-scope-boundary

本能力 SHALL ⛔ **不**声称：由声明面表达**出站响应策略** · 可替代既有 6 个手写协议引擎 · **闭合了仿真回环** · 本仓产物是 ArchForge 的拓扑设计真源（`ADR-CEP-00` 决策 1）。

#### Scenario: 表述边界可机判

- **WHEN** 扫描本能力的产物与文档
- **THEN** ⛔ SHALL NOT 出现「生成了插件代码」「可替代 6 个手写引擎」「协议语义已验证」「时序已建」「本仓是拓扑设计真源」「本 change 闭合了仿真回环」类表述（字面扫描，照 `cep_ssp_check.sh` 措辞禁令同型）
- **AND** 若某条跨边界流的载荷无法判别其对应 SSP 事件 ⇒ 该流的事件集 SHALL 被收窄并登记（⛔ 不得引入条件分支表达 —— 那属 DSL，撞 `ADR-CEP-24` 决策 1.3）
