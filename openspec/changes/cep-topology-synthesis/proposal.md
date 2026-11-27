# proposal: cep-topology-synthesis —— SSP 驱动的状态语义 + 声明式事件映射 + 拓扑生成器

> **来源**：objective `.rddf/roadmap/objectives/obj-cep-ssp-driven-pipeline.md` **§4.2（SYN-2 · 首个 change）** · 台账 **Entry #564**（立项授权）· Entry #563（objective 立项）
> **范围前置裁决**：`.rddf/reviews/cep-ssp-pipeline-rulings.md` **v2**（oracle 首版 `REJECT` → 9 条必改全闭合）—— 本 change 只落 **`SYN-D2`**；`SYN-D1`（SSP 定位形态/冻结边界）与 `SYN-D3`（仿真器产 metrics）由后续 change 承担
> **形态**：**SSP 驱动的状态语义**（迁移 + perm 投影由表驱动）**+ 声明式 `event_map`**（回调 → SSP 事件）**+ 协议中立出站策略** ⇒ ⛔ **不生成插件代码**（交付物 = 1 个引擎类型 + 1 张映射表）
> **优先级**：P1 | **阶段**：phase-10 | **分类**：core-impl | **类型**：feature

## Why

现状（objective §1.2 的四个断点）：SSP **只被**校验/解释消费（`[IAG-09]/[IAG-10]` + 档 0 解释器）⇒ **不产出任何可运行物**；拓扑 JSON 里的协议绑定**手写**；拓扑生成器只做物理结构、**不知道协议**。
⇒ 「**声明了一个协议**」与「**跑起来一个仿真**」之间**没有链路**。本 change 交付这条链路的**前半段**：把 SSP 变成**可运行的协议行为**（引擎）与**可生成的拓扑骨架填充**（模板 + 生成器）。

| 依据 | 内容 |
|---|---|
| `ADR-CEP-18` 决策 4 | 演进方向 = 输入 SSP 描述、输出 **ProtocolEngine 插件**（⛔ 不是 Murϕ FSM）|
| `ADR-CEP-07` 决策 3 | 插件注册机制（`REGISTER_MODULE`）⇒ 引擎**编译期注册一次**、运行期由 `params` 选 SSP |
| `ADR-CEP-24` 决策 2.2 | 声明面须**机器可序列化 / 可逐格 diff / 来源可归因** ⇒ 生成物的**字段级 provenance** |
| `ADR-CEP-12` 裁决① | 「协议**是什么**」与「协议**怎么投影到 stub cache**」**分层**；`protocol_instances.json` 是 ArchForge **派生副本**（逐字段严格相等）⇒ 事件映射 ⛔ **不得**落实例声明 |
| `ADR-CEP-00` 决策 1 | 本仓产物是**可运行的参考示例**，⛔ 不是 ArchForge 的拓扑设计真源 |
| `SYN-D2`（v2 裁决）| 引擎纯虚面 = **10 条**；跨 Stub↔PE 边界流 = **5 条**；`anchor → 回调` **不可唯一推导**；`Cap/Grow/Prune/Report` **不需** `event_map` |

**硬事实（决定了本 change 的形状，⛔ 不可绕）**：
1. `AnchorInfo` = `{anchor, name, flow, remote}` ⇒ **无 perm / snoop_type / dirty 判别列**；判别空间 `Perm(4) × SnoopType(3)` **装不下** 14 锚 + 私有事件 ⇒ 事件映射**必须显式声明**。
2. 既有手写引擎的实证：MESIF **E-3**（`on_request` **只记账不迁态**）· **E-4**（`on_completion(WRITEBACK)` ⇒ `RdUnique` **后接** `Wr`，是**序列**且依赖前序动作）⇒ `event_map` 必须允许**序列**与**空**。
3. `CohIfBundle` 的 `flow_id` 域恰 **5** 值且 `BUNDLE_FIELD_WIDTH` **编译期锁死** ⇒ 本 change ⛔ 不改 bundle。

## What Changes

| # | 件 | 新/改 | 要点 |
|:--:|---|:--:|---|
| **1** | `include/tlm/cep/ssp_driven_protocol_engine.hh` | 🆕 | 通用引擎壳：实现**全部 10 条**纯虚；**E2E 只激活 5 条**跨边界流（其余 5 条记账/空实现 + 注释）；状态迁移与 perm 投影由 SSP 表驱动（复用 `ssp_interpreter` 的语义）；`REGISTER_MODULE` **一次**；`params.ssp_id` / `params.ssp_doc_path` / `params.event_map_path` |
| **2** | `include/tlm/cep/ssp_event_maps.json` + `ssp_event_maps.schema.json` | 🆕 | **声明式事件映射**（`ssp_id` 键）：`{<ssp_id>: {<flow>: {<判别键>: <事件名> \| [<事件名>…] \| []}}}` ⇒ 支持**序列**（E-4）与**空**（E-3）；**私有事件缺映射 ⇒ 红**。**诞生即不冻结**（同 `perm_upgrades.json` 先例 · `ADR-CEP-12` SU 2026-11-26 裁决①）|
| **3** | `configs/cep/templates/*.template.json` + 示例 | 🆕 | **生成模板**三块：`skeleton`（modules）· `protocol_slots`（bridge 槽）· `fillable`（**允许由 SSP 填充**的字段白名单）；⚠️ 该目录须加入 `config_type_registration_check.sh` 的**排除表**（同 `configs/param_rules` 先例）|
| **4** | `tools/ssp_gen_topology.py` | 🆕 | 生成器：`--ssp-file --template --out`；**幂等**（两次字节相同）· **越权拒绝**（白名单外字段 ⇒ 红）· **fail-closed**（引用不存在的 SSP/实例 ⇒ 非零退出 + 固定红因签名）· 写盘 **`os.replace`**（原子）· **字段级 provenance**（来源 = `ssp` / `instance` / `template`）|
| **5** | `test/test_cep_ssp_driven_engine.cc` · `test/test_cep_ssp_gen_topology.sh` | 🆕 | 正控 + **负控 4 条**（换 SSP ⇒ 字段必变 · 缺槽 ⇒ 红 · 越权 ⇒ 红 · 幂等）|
| **6** | `scripts/test/config_type_registration_check.sh` | 🔧 | 排除表加 `configs/cep/templates` |
| **7** | `openspec/specs/cep-topology-synthesis/spec.md` | 🆕 | 新 capability（archive 时合并进 main specs ⇒ **archive 阶段一次五步链**）|

## Capabilities

### New Capabilities

- `cep-topology-synthesis` —— SSP 驱动的协议引擎（状态语义数据驱动 + 声明式事件映射）+ 拓扑生成模板与生成器（幂等 / 越权拒绝 / fail-closed / 字段级 provenance）。

### Modified Capabilities

- 无（`configs/cep/templates` 只是**闸排除表**的一行，不改判据语义）。

## Impact

- **代码**：1 个新引擎头 · 1 个新声明源（json + schema）· 1 个新工具 · 2 个新测试题 · 1 处闸排除表。
- **冻结面**：⚠️ **本 change 零冻结面**（新件均 born-unfrozen；`tools/ssp_gen_topology.py` 不在 `FROZEN_GLOBS` 的 3 个枚举件内）⇒ **不需五步链**；但 **archive 时**新增 main spec 命中 `openspec/specs/cep-*/spec.md` glob ⇒ **archive 阶段一次五步链**。
- **对既有判据**：⛔ 零回归（新引擎是**新增类型**；不改 `ssp_loader` / `ssp_interpreter` / 装配闸 / 6 个手写引擎）。
- **KPI**：占 **1 个** OpenSpec Proposed slot（⚠️ 活口径以 `openspec list --json` 实测为准）。
- **表述纪律**：⛔ 不得说「由 SSP 生成了插件代码」· ⛔ 不得说「可替代 6 个手写引擎」· ⛔ 不得说「协议语义已验证」（零时序）· ⛔ 不得据此主张本仓是拓扑设计真源。

## 验收标准

> ⚠️ 每条都必须有**机判载体**；⛔ 不得以「幂等绿」代替「改一格行为变」。

- [ ] **AC-1（引擎数据驱动）**：`SspDrivenProtocolEngine` 的迁移与 perm 投影由 SSP 表驱动 —— **改 SSP 一格 ⇒ 引擎行为随之变化**（判别力正/反）；且**同 SSP + 同事件序列 ⇒ 同结果**。
- [ ] **AC-2（10 条纯虚 + 5 条激活）**：引擎实现全部 **10 条**纯虚；E2E 路径只**激活 5 条**跨 Stub↔PE 流（`kCohIfFlowCount = 5`）；其余 5 条有**记账/空实现 + 注释**说明（⛔ 不静默 no-op）。
- [ ] **AC-3（事件映射声明化）**：`ssp_event_maps.json` 支持**事件名 / 数组 / 空数组**三形态；**私有事件缺映射 ⇒ 红**（固定红因签名）；`Cap/Grow/Prune/Report` **不要求**映射（由 perm 投影承担）。
- [ ] **AC-4（模板三块 + 越权拒绝）**：模板含 `skeleton` / `protocol_slots` / `fillable` 三块；模板要求生成器填**白名单外**字段 ⇒ **红**（⛔ 不是自证字段）。
- [ ] **AC-5（生成器幂等 + 两条反向）**：同输入两次生成**字节相同**（⛔ 必要不充分）；① 换 SSP ⇒ 指定字段**必变** ② 模板缺必填槽 / 引用不存在的 SSP 或实例 ⇒ **非零退出 + 固定红因签名**。
- [ ] **AC-6（生成物可用）**：生成的拓扑 JSON 通过装配闸 `[IAG-01]~[IAG-10]`（`run_instance_assembly_gate` PASS）且通过 `config_type_registration_check`；生成物落**确定名目录**（⛔ 不污染 `configs/`）。
- [ ] **AC-7（字段级 provenance）**：生成物每个被填字段标注来源 ∈ {`ssp`, `instance`, `template`}；⚠️ 该 provenance **不**声称解决审计 D-4（协议族标记）。
- [ ] **AC-8（零回归）**：6 个手写引擎 · `ssp_loader`（E1~E16）· `ssp_interpreter` · 装配闸全绿；`openspec validate --specs --strict` 不新增红。
- [ ] **AC-9（表述纪律）**：本 change 的产物与文档 ⛔ 不出现「生成了插件代码 / 可替代 6 个手写引擎 / 协议语义已验证 / ArchForge 拓扑真源」类表述。

## Out of Scope（⛔ 逐条）

1. **出站响应策略的声明化** —— `SYN-D2` 裁定为**协议中立固定策略**；完整 6 个手写引擎的响应 glue（含 E-3/E-4 那类上下文相关转移）**不可由声明面表达** ⇒ 登记为**表达力边界**。
2. **SSP 的落点/定位形态**（`cep.ssps` 四形态 + `configs/cep/{std,user}/` + 冻结边界）⇒ **SYN-1**。
3. **端到端仿真**（仿真器产 4 件套 + `protocol_path_msgs` + user-defined 实例）⇒ **SYN-3**。
4. **改 `CohIfBundle`**（`BUNDLE_FIELD_WIDTH` 编译期锁死）· **改 6 个手写引擎** · **引入 DSL**（撞 `ADR-CEP-24` 决策 1.3）。
5. **瞬态态 / 在飞事务生成**（S3 `ADR-CEP-26` · MSD 前置）· **时序 / hop**（S2 `ADR-CEP-25`）。
6. **拓扑结构的设计与探索**（ArchForge 真源 2）。
