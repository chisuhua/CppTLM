# proposal: cep-topology-synthesis —— SSP 驱动的状态语义 + 声明式事件映射 + 拓扑生成器

> **来源**：objective `.rddf/roadmap/objectives/obj-cep-ssp-driven-pipeline.md` **§4.2（SYN-2 · 首个 change）** · 台账 **Entry #564**（立项授权）· Entry #563（objective 立项）
> **范围前置裁决**：`.rddf/reviews/cep-ssp-pipeline-rulings.md` **v2**（oracle 首版 `REJECT` → 9 条必改全闭合）—— 本 change 只落 **`SYN-D2`**
> **形态**：**SSP 驱动的状态语义**（迁移 + perm 投影由表驱动）**+ 声明式 `event_map`**（回调 → SSP 事件）**+ 协议中立出站策略** ⇒ ⛔ **不生成插件代码**（交付物 = 1 个引擎类型 + 1 张映射表）
> **优先级**：P1 | **阶段**：phase-10 | **分类**：core-impl | **类型**：feature

## Why

现状（objective §1.2 的四个断点）：SSP **只被**校验/解释消费（`[IAG-09]/[IAG-10]` + 档 0 解释器）⇒ **不产出任何可运行物**；拓扑 JSON 里的协议绑定**手写**；拓扑生成器只做物理结构、**不知道协议** ⇒ 「声明了一个协议」与「跑起来一个仿真」之间**没有链路**。本 change 交付这条链路的**前半段**。

| 依据 | 内容 |
|---|---|
| `ADR-CEP-18` 决策 4 | 演进方向 = 输入 SSP 描述、输出 **ProtocolEngine 插件**（⛔ 不是 Murϕ FSM）|
| `ADR-CEP-07` 决策 3 / 4 | 插件注册机制；**10 条 canonical 流全部纯虚**（类型系统保证覆盖）|
| `ADR-CEP-24` 决策 1.3 | ⛔ 排除**语言级扩展点**（DSL / 解析器 / IR）⇒ 本 change 的 `event_map` 必须保持**纯数据查表**（见 AC-3）|
| `ADR-CEP-24` 决策 2.2 | 声明面须机器可序列化 / 可逐格 diff / 来源可归因 |
| `ADR-CEP-12` 裁决① | `protocol_instances.json` 是 ArchForge **派生副本**（逐字段严格相等）⇒ 事件映射 ⛔ **不得**落实例声明 |
| 既有纪律 | ⭐ **引擎不解析 JSON**（`tilelink_protocol_engine.hh:37` 逐字：声明是唯一真源、由装配方注入）⇒ 本引擎取**注入式** API |

**硬事实（决定本 change 的形状）**：① `AnchorInfo` 无判别列、判别空间装不下 14 锚 ⇒ 事件映射**必须显式**；② MESIF `E-3`（只记账）· `E-4`（一回调 ⇒ 两事件）⇒ 值须支持**序列**与**空**；③ `snoop_resp` 的真实载荷有 **3 维**（`hit` × `dirty` × `line_state`，后者 5 值）⇒ 判别键须取**载荷域全组合**（⛔ 不设 `*` 默认分支，否则即成 DSL）。

## What Changes

| # | 件 | 新/改 | 要点 |
|:--:|---|:--:|---|
| **1** | `include/tlm/cep/ssp_driven_protocol_engine.hh` | 🆕 | 通用引擎壳（**非模板 N=2 外壳**，照 `CohIfNullProtocolEngine` 先例）：实现 10 条纯虚；**按地址** `map<addr, state>`（SSP `states[0]` 为初始态）；取**注入式** `set_ssp_tables(doc, event_map)`（⛔ 引擎不读文件）；`check_event_map()` + `check_ssp_document()` 在注入后调用，失败 ⇒ `ready()==false` + 固定码 |
| **2** | `include/tlm/cep/ssp_event_maps.json` + `.schema.json` | 🆕 | 声明式映射（`ssp_id` 键）：**值 = 事件名 / 事件名数组 / `[]`**；<br>**判别键 = 载荷域全组合（无 `*`、无优先级）**：`request`/`completion` → `perm`(4 含 `none`) · `snoop` → `snoop_type`(3) · `snoop_resp` → `hit(2)×dirty(2)×line_state(5)` = 20 · `writeback` → `dirty`(2)。**诞生即不冻结**（同 `perm_upgrades.json` 先例）|
| **3** | `configs/cep_templates/*.template.json` | 🆕 | **生成模板**三块：`skeleton` / `protocol_slots` / `fillable`。⚠️ 落点**避开** `configs/cep/`（SYN-1 的裁决规则 1/8：该目录只认 `std/`+`user/`）|
| **4** | `tools/ssp_gen_topology.py` | 🆕 | 生成器：`--ssp-file --template [--instance] --out [--check]`；幂等 · **越权拒绝** · fail-closed（`[GEN-01..06]`）· 原子写 · **provenance 走旁挂文件**（⛔ 不内嵌产物 ⇒ 保幂等）|
| **5** | `test/test_cep_ssp_driven_engine.cc` · `test/test_cep_ssp_gen_topology.sh` | 🆕 | 正控 + **负控**（换 SSP ⇒ 字段必变 · 缺槽 · 越权 · 幂等 · `--check` 零写）|
| **6** | `include/chstream_register.hh` · `scripts/test/cep_engine_capabilities_check.sh` · `CMakeLists.txt` | 🔧 | 注册新引擎（`REGISTER_CHSTREAM_BIDIRECTIONAL_NAMED`）· 引擎头白名单 **6 → 7**（该闸纪律逐字「出现新引擎即红」）· 生成物登记 `CPPTLM_CEP_VALIDATION_CONFIGS`（C6）|
| **7** | `openspec/specs/cep-topology-synthesis/spec.md` | 🆕 | 新 capability（archive 时合并进 main specs ⇒ **archive 阶段一次五步链**）|

## Capabilities

### New Capabilities

- `cep-topology-synthesis` —— SSP 驱动的协议引擎（状态语义数据驱动 + 声明式事件映射）+ 拓扑生成模板与生成器（幂等 / 越权拒绝 / fail-closed / 旁挂 provenance）。

### Modified Capabilities

- 无（`cep_engine_capabilities_check.sh` 的白名单是**闸清单**，不是能力契约）。

## Impact

- **代码**：1 个新引擎头 · 1 个新声明源（json + schema）· 1 个新工具 · 2 个新测试 · 3 处闸/注册面。
- **冻结面**：⚠️ **本 change 零冻结面**（新件均 born-unfrozen）⇒ 不需五步链；**archive 时**新增 main spec 命中 `openspec/specs/cep-*/spec.md` glob ⇒ 一次五步链。
- **对既有判据**：⚠️ **两处会红（须本 change 内修，不是"零回归"）**：① `cep_engine_capabilities_check.sh` 的「恰 6 个引擎头」⇒ 白名单 6→7；② `cep_hop_timing_capabilities_check.sh` 对每个 `*_protocol_engine.hh` 扫 hop/latency token ⇒ 新头须零此类 token（并核该闸的白名单形态）。其余（`ssp_loader` / `ssp_interpreter` / 装配闸 / 6 个手写引擎）零回归。
- **KPI**：占 **1 个** OpenSpec Proposed slot（⚠️ 活口径以 `openspec list --json` 实测为准）。
- **⛔ 本 change 的边界（必须写在明处，防误读）**：
  1. ⛔ **不闭合仿真回环** —— 「一条命令跑出 4 件套」属 **SYN-3**；本 change 只到「生成物可用 + 引擎可注入并驱动」。
  2. ⛔ **新增 SSP 的通道不在本 change** —— 新增协议须改**冻结**的 `include/tlm/cep/ssps.json`（且私有事件须 `architect_approval`）⇒ 用户侧可写通道 = **SYN-1**（`configs/cep/user/`）。本 change 的 E2E/测试**只用已登记 SSP**。
  3. ⛔ **模板 ≠ 规模参数化** —— `skeleton` 是**常量骨架**（非 `N`/维度参数化）；若需要规模参数化，另立议题，⛔ 不在本 change 声称。

## 验收标准

> 每条都须**可独立机判**；⛔ 不得以「幂等绿」代替「改一格行为变」；⛔ 不得以「编译通过」代替实现。

- [ ] **AC-1（引擎数据驱动 · 判别力）**：用**两份只差一格**的**内存内** SSP 文档（⛔ 不改冻结的 `ssps.json`）驱动同一事件序列，断言目标态 **A ≠ B**；且同一文档两次解释结果**完全相同**。
- [ ] **AC-2（10 条纯虚 · 三层可机判）**：① `static_assert(!std::is_abstract_v<SspDrivenProtocolEngine>)`；② 5 条**非**激活流各配**独立计数器**，测试断言「被调用后**任何地址的 SSP 状态不变**」；③ 5 条**激活流各一条**「按 `event_map` 变化」的断言（否则 `on_snoop_resp` / `on_writeback` 为 no-op 也算通过）。
- [ ] **AC-3（事件映射纯数据 + 校验入口）**：`event_map` 的键集 **== 载荷域全组合**（`request`/`completion` 4 · `snoop` 3 · `snoop_resp` 20 · `writeback` 2）⇒ **无 `*`、无优先级、无默认分支**；`check_event_map()` 在注入后调用，失败 ⇒ `ready()==false` + 固定码 `[SSPENG-01..05]`（含 **`[SSPENG-05]`**：事件自带 `flow` 与所在 flow 不符 ⇒ 红）。
- [ ] **AC-4（`fillable` = 双向行为判据）**：`fillable` 的键集 **== 生成器的写操作集合**；反向：**从 `fillable` 删一条 ⇒ 该字段的生成必失败**（`[GEN-04]`）；`fillable` 为空对象 ⇒ `[GEN-05]`。
- [ ] **AC-5（生成器幂等 + 两条反向 + `--check` 零写）**：同输入两次字节相同；① 换 SSP ⇒ SSP 来源字段**必变**；② 缺槽 / 未声明 SSP / 未声明实例 ⇒ **非零退出 + `[GEN-01/02/03]`**；`--check` ⇒ **只读内存比对、零写盘**（文件不存在给固定码 `[GEN-06]`）。
- [ ] **AC-6（生成物落顶层并受 IAG 校验）**：生成物落 **`configs/cep_<name>.json` 顶层**（与裁决 §① #9 / V-D1-5 一致）**并登记 `CPPTLM_CEP_VALIDATION_CONFIGS`**（C6）⇒ 通过装配闸 `[IAG-01]~[IAG-10]`。
- [ ] **AC-7（provenance 可判）**：旁挂 `<out>.provenance.json`（⛔ 不内嵌产物 ⇒ 保幂等），其键集 **== 生成器写操作集合**；路径键做规范化/摘要（⛔ 记录 CWD 相关绝对路径）；⚠️ 该 provenance **不**解决审计 D-4。
- [ ] **AC-8（回归与点名）**：`[cep]` / `ctest` / `scripts/test/cep_*.sh` 全绿；**点名**：`cep_engine_capabilities_check.sh`（白名单 6→7）· `cep_hop_timing_capabilities_check.sh`（新头零 hop/latency token）· `cep_freeze_check.sh`（新 JSON **不**入冻结集，显式声明）· `cep_iag_gate_reconcile_check.sh` 的 C6（生成物已登记）。
- [ ] **AC-9（表述纪律 · 字面扫描可判）**：照 `scripts/test/cep_ssp_check.sh` 的措辞禁令同型机判：本 change 的产物与文档 ⛔ 不含「生成了插件代码」「可替代 6 个手写引擎」「协议语义已验证」「本仓是拓扑设计真源」「本 change 闭合了仿真回环」。

## Out of Scope（⛔ 逐条）

1. **出站响应策略的声明化** —— `SYN-D2` 裁定为**协议中立固定策略**；完整 6 个手写引擎的响应 glue **不可由声明面表达** ⇒ **表达力边界**（登记于 objective §2）。
2. **SSP 定位形态/冻结边界/用户可写通道** ⇒ **SYN-1**。
3. **端到端仿真闭环**（一条命令 + 4 件套 + `protocol_path_msgs` + user-defined 实例）⇒ **SYN-3**。
4. **改 `CohIfBundle`**（`BUNDLE_FIELD_WIDTH` 锁定）· **改 6 个手写引擎** · **引入 DSL**（撞 `ADR-CEP-24` 决策 1.3）。
5. **瞬态态 / 在飞事务**（S3）· **时序 / hop**（S2）· **拓扑结构设计与探索**（ArchForge 真源 2）。
6. **模板的规模参数化**（`N` / 维度）—— 见 Impact 的边界 3。
