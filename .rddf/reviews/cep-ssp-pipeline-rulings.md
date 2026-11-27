# architect 裁决：SSP 驱动流水线的三个架构取舍（`SYN-D1` / `SYN-D2` / `SYN-D3`）

> **裁决日**：2026-11-27 · **角色**：architect · **版本**：**v2（oracle `REJECT` 后重写）**
> **上游**：objective `.rddf/roadmap/objectives/obj-cep-ssp-driven-pipeline.md`（用户指令 + metis 1 轮）· 台账 **Entry #563**
> **审查**：`.rddf/reviews/cep-ssp-pipeline-oracle.md`（oracle 1 轮 · 首版判定 **`REJECT`** · 9 条执行前必改 + 3 条可后补 · **本版逐条处置**）
> **性质**：三份**范围前置**裁决。⛔ 不改任何 ADR 的结论 · ⛔ 不改 `ADR-CEP-00` 决策 1 的权威分层 · ⛔ 不宣称档位升级（全部停在**档 0**）。
> ⚠️ **三份合并为一份的理由**：同一个架构面（输入面 / 引擎面 / 证据面）的三个**互相约束**的取舍 —— 「输入面的形态由引擎面的映射需求决定」这条依赖跨文档会丢。⛔ 不是「一篇承载多个独立决策点」。

---

## ⓿ oracle 首版 `REJECT` 的处置表（9 必改 + 3 可后补 · **全部已落**）

| # | oracle finding（已逐条实测复核为真）| 处置 |
|:--:|---|---|
| 1 | **D2 事实表 #1 错**：纯虚面是 **10 条**（`protocol_engine_base.hh:295-310`），不是 4 条；其中 **6 条是响应流** | ✅ 已改（§2 事实 #1）。并裁定**E2E 只激活 5 条跨 Stub↔PE 流**（`kCohIfFlowCount = 5`）|
| 2 | **「锚表唯一推导」不成立**：`AnchorInfo` 只有 `{anchor, name, flow, remote}` ⇒ **无 perm/snoop_type/dirty 判别列**；判别空间 `Perm(4) × SnoopType(3)` 装不下 14 锚 + 私有事件 | ✅ 已改：删除「唯一推导」，改为「**锚 → 回调不唯一** ⇒ 入站映射必须声明」|
| 3 | **`Cap/Grow/Prune/Report` 不需要 event_map**（本地权限转移由 perm 投影承担，不经回调）| ✅ 已改：V-D2-2 只针对**私有事件**；四锚归 perm 投影 |
| 4 | **D1 的 `cep.ssps` 是「0 形态」不是「三形态」**（措辞与实质不符）| ✅ 已改：明确为「**新建**（含新增第四形态）」，并写死 9 条解析规则 |
| 5 | **D1 规则 #3（根目录零 `.json`）与索引位置自相矛盾** | ✅ 已改：**放弃索引文件**，改**目录形态**（根目录只放 `std/`、`user/` ⇒ 无冲突）|
| 6 | **D1 的冻结承诺无闸**：`std` 没进 `FROZEN_GLOBS`；且 `glob` 空匹配**静默冻结 0 件** | ✅ 已改：把 `configs/cep/std/*.json` 写进 `FROZEN_GLOBS` + 新增**空 glob 断言**（匹配数 > 0）|
| 7 | **D3 把 flit 级计数写 `total_transactions` = 档 0 冒充**（该键的定义 = 「**完成事务总数**」，`ADR-CEP-06:57`）| ✅ 已改：新增键 `protocol_path_msgs` 承载收发计数；`total_transactions` / `transactions_per_cycle` 保持 `not-collected` |
| 8 | **D2 落点撞 `ADR-CEP-12` 分层**（`protocol_instances.json` 是 ArchForge **派生副本** + 逐字段严格相等）| ✅ 已改：`event_map` 落**独立的 born-unfrozen 声明源** `include/tlm/cep/ssp_event_maps.json`（同 `perm_upgrades.json` 先例）|
| 9 | **D1/C6 的相互作用写反了**：让生成物躲进子目录 = 逃出 `validate_topology` 校验 | ✅ 已改：生成的示例拓扑**落顶层并登记 C6**（⛔ 不躲）|
| 10 | 可后补：`parse_registered_ssp_ids` 改调 loader API | ✅ 收入 `SYN-T1c`（已列为必做，非后补 —— 文本扫描在目录形态下**必然失效**）|
| 11 | 可后补：脚本级闸（`cep_ssp_check.sh` 的 D-2/D-3/A-9、`README`）未列入迁移清单 | ✅ 收入 `SYN-T1c` 的 ② 类 |
| 12 | 可后补：wrapper 归属（`h5py` + `render_report.py`）别让 `main.cpp` 承担 HDF5 | ✅ 已改：§3 明确 wrapper = `scripts/cep/ssp_e2e_run.sh` |

**另采纳 oracle 的替代方案**：「**目录扫描**（第四形态）」取代首版的「索引文件」—— 理由：无第二层间接、无索引漂移闸、无嵌套/逃逸、冻结边界由目录直接表达。

---

## ① `SYN-D1` —— SSP 的定位形态与冻结边界

### 事实

| # | 事实 | 锚点 |
|:--:|---|---|
| 1 | `cep.protocol_instances` 支持三形态（路径 / 内联 / 缺省），含「显式给了却 0 实例 ⇒ 红」「类型非法 ⇒ `source_error`」 | `instance_assembly_loader.hh` |
| 2 | ⚠️ `cep.ssps` **当前 0 形态**：只有硬编码 `kDefaultSspsPath`（⛔ 无 config 覆盖、⛔ 无内联）| 同上（唯一读取点）|
| 3 | `include/tlm/cep/ssps.json` **在 M1 冻结集**；其**唯一**守护是 V-24-2 对 2 个内置 SSP 的逐格对账 ⇒ **第三个及以后的 SSP 零对照面** | `scripts/test/cep_freeze_check.sh` |
| 4 | 硬编码引用 `ssps.json` 的消费者 = **16 个文件**（`test/` 8 · `scripts/` 3 · `include/` 5）| 实测 |
| 5 | `test/cep_adr_parser.hh` 的 `parse_registered_ssp_ids()` = **纯文本扫描**（限定 `"ssps"` 数组段，**假设单文档**）⇒ 目录形态下**必然失效** | 该文件 |
| 6 | `config_type_registration_check.sh` 用 `os.walk("configs")`（只排除 `param_rules`）⇒ 对**无 `modules`** 的 JSON **不报红**（`collect()` 是 `for m in modules or []`）| 该闸 |
| 7 | `cep_iag_gate_reconcile_check.sh` 的 **C6** = 「顶层 `configs/cep_*.json` 数量 == `validate_topology` 清单」⇒ 其**意义**是「所有顶层 cep 配置都被 IAG 校验」| 该闸 |

### 裁定：**目录形态（第四形态）**

`cep.ssps` 的四形态：

| 形态 | 语义 |
|---|---|
| 字符串（指向**文件**）| 单文档 |
| 字符串（指向**目录**）| ⭐ **第四形态**：扫 `<dir>/std/*.json` + `<dir>/user/*.json` 并**合并** |
| 对象 / 数组 | 内联 |
| 缺省 | 落默认（`configs/cep/`）|

⛔ 否决「索引文件」（首版方案）：多一层间接 + 需**索引↔目录漂移闸** + 与「根目录零 `.json`」自相矛盾。
⛔ 否决「路径数组」（第五形态）：数组承载不了**文件级冻结**，且再增一形态无收益。

**9 条解析规则（缺一条即留洞）**：

1. **只认 `std/` 与 `user/` 两个子目录**，**不递归**（depth = 1），⛔ 其它子目录忽略或红（取「红」，见规则 8）；
2. ⛔ **绝对路径外的逃逸**：`realpath` 必须仍在给定目录内（防 `..`）；
3. ⛔ **symlink**（冻结按路径匹配、内容却指向外部 ⇒ 冻结可被绕过）；
4. 相对路径 **相对 CWD**（与 `kDefaultSspsPath` 的现状语义**一致** ⇒ ⛔ 不改既有跨工作目录行为）；
5. 判等前做**路径规范化**（`./std/a.json` ≡ `std/a.json`）；
6. **空目录 / 解析出 0 个 SSP ⇒ 红**（对齐 `protocol_instances` 的「显式给了却 0 ⇒ 红」）；
7. ⭐ **`std/` 文件 ⛔ 不得带 `source: user_defined`；`user/` 文件必须带**（与 `[IAG-10]` 的判定面一致 ⇒ 否则「按目录冻结」与「按声明自述」两条边界互相拆台）；
8. 目录出现**其它子目录**或**根级 `.json`** ⇒ 红（⛔ 不静默忽略 —— 静默忽略会让「逐件在/不在」对它们空真）；
9. loader 必须返回**合并后文档**（所有消费者都吃整份 doc：`ssp_interpreter` / `instance_assembly_gate` / `ssp_loader` 的 id 集合），⛔ 不能只合并 id 列表。

**冻结边界（可机器判 · 逐字）**：

- `configs/cep/std/*.json` **逐件**进 `FROZEN_GLOBS`；⭐ **并新增「glob 匹配数 > 0」断言**（否则 `glob.glob` 空匹配会**静默冻结 0 件**）；
- `configs/cep/user/*.json` **不在**该 glob；
- **`configs/cep/` 根级 `.json` 计数 = 0**（目录形态下根级只放两个子目录 ⇒ 无冲突）；
- 同名判定按 **`id`**（⛔ 不按文件名）；
- 旧 `include/tlm/cep/ssps.json` **移出冻结面**（C-1b 声明行）· ⛔ 不留双真源。

**⭐ 迁移后不能比现状退化**：现状 `ssps.json` 在冻结集；迁移后若 `std/*.json` 未入集，则**第三+ 个 SSP 连「变更需授权」都没了** ⇒ 本裁决把「入集 + 空 glob 断言」列为 `SYN-1` 的**第一条 AC**。

⚠️ **C6 的正确方向（首版写反了）**：生成的示例拓扑**应落在顶层** `configs/cep_*.json` **并登记 C6 清单**（⇒ 它会被 `validate_topology` 校验）；⛔ **不得**为了躲 C6 而塞进子目录（那等于**逃出** IAG 校验）。

### 后果 / 代价

- **正面**：零间接层；无漂移闸；冻结边界由目录直接表达；用户加 `user/*.json` 而 **loader 零改动**。
- **负面**：`cep.ssps` 多一个形态（与 `protocol_instances` **不同构** —— ⚠️ **明示接受**：loader 本来就要改，且「不同构」不是硬约束）；**16 处消费者迁移**（`SYN-T1c`）。
- **风险 R-D1**：目录内**多文档 `id` 冲突** ⇒ 必须红（由规则 9 的合并点判）。

---

## ② `SYN-D2` —— 引擎的实现路线与**表达力边界**

### 事实（⚠️ 首版此表有错，已修正）

| # | 事实 | 锚点 |
|:--:|---|---|
| 1 | ⭐ 引擎纯虚面 = **10 条**：`on_request` / `on_completion` / `on_snoop` / `on_snoop_resp` / `on_writeback` / `on_forward_data` / `on_back_invalidate` / `on_address_resolve` / `on_barrier` / `on_snoop_completion_ack`（**6 条是响应面**）| `protocol_engine_base.hh` |
| 2 | ⭐ **跨 Stub↔PE 边界的流只有 5 条**（`kCohIfFlowCount = 5`：`request` / `completion` / `snoop` / `snoop_resp` / `writeback`）；另 5 条流**不跨该边界** | `cep_coherence_bundles_tlm.hh` |
| 3 | ⭐ `CohIfBundle` **无事件名 / opcode 字段**；载荷 = `flow_id` + `perm`(4 值) + `snoop_type`(3 值) + `dirty` + `atomic` + `size` + `transaction_id`，且 `BUNDLE_FIELD_WIDTH` **编译期锁死** | 同上 |
| 4 | ⭐ `AnchorInfo` = `{anchor, name, flow, remote}` ⇒ **无 perm/snoop_type/dirty 判别列** | `event_alphabet.hh` |
| 5 | 判别空间 = `Perm(4) × SnoopType(3) × dirty(2)` ⇒ **装不下** 14 锚 + 私有事件 ⇒ **锚 → 回调不唯一** | 同上 + `stub_cache_core.hh` |
| 6 | 既有手写引擎的实证：MESIF **E-3**（`on_request` 只记账、不迁态；本地请求走 `submit_local_request()`）· **E-4**（`on_completion(WRITEBACK)` ⇒ `RdUnique` 后接 `Wr`，是**事件序列**且依赖前序动作）| `mesif_protocol_engine.hh` |
| 7 | `ADR-CEP-12` 裁决①：`protocol_instances.json` 是 ArchForge **派生副本**，`cep_decl_alignment_check.sh` 要求**逐字段严格相等** ⇒ ⛔ 不得承载本仓单方字段 | `ADR-CEP-12` · 该闸 |

### 裁定：**(a) 通用引擎壳 + 声明式 `event_map` + 协议中立出站策略**，并**明确三段分工**

| 段 | 是否由声明驱动 | 说明 |
|---|---|---|
| **状态迁移面** | ✅ **SSP 数据驱动**（`ssp_interpreter` 已证）| 「改 SSP 一格 ⇒ 行为变」的**主体** |
| **入站事件映射**（回调 → SSP 事件）| ⚠️ **声明驱动，但必须显式**（`event_map`）| 事实 4/5/6：锚表**无判别列**、载体**无事件名**、且一个回调可以是**序列**或**空** ⇒ ⛔ 不可推导 |
| **出站响应策略**（6 条响应流）| ❌ **协议中立固定策略** | 该策略是**对等端模型**的，不是协议语义 ⇒ 与 SSP 无关 |

**`event_map` 的落点（⚠️ 首版落错）**：**独立的 born-unfrozen 声明源** `include/tlm/cep/ssp_event_maps.json`（+ 同名 schema，`ssp_id` 为键）。
- ⛔ **不得**落 `protocol_instances.json`（事实 7：ArchForge 派生副本 + 逐字段严格相等）；
- ⛔ **不落**生成模板的 `protocol_slots`（同一 SSP 在多个模板重复 ⇒ 语义分叉）；
- 先例：`perm_upgrades.json`（`ADR-CEP-12` SU 2026-11-26 裁决①「诞生即不冻结」）。
- 内容形态：`{ "<ssp_id>": { "<flow>": { "<perm|snoop_type|... 判别键>": <事件名 或 事件名数组 或 []> } } }` ⇒ **允许序列**（E-4）· **允许空**（E-3）。

**`Cap/Grow/Prune/Report`（⚠️ 首版分类错）**：它们是**本地权限转移**（`flow == nullptr`，不经任何回调）⇒ **不需要 `event_map`**；其语义由 `ssp_interpreter` 的 **perm 投影**承担。`event_map` 只针对**私有事件**与**跨边界流上的事件**。

**⭐ 表达力边界（须登记进 objective §2，⛔ 不得假装能生成）**：

1. **完整 6 个手写引擎**的**响应策略**（含 `E-3`/`E-4` 那类上下文相关的 glue）**不可**由声明面表达 ⇒ ⛔ 本 objective **不主张**能替代它们；
2. 本 objective 的「通用引擎」= **在 E2E 最小骨架内**可用（该骨架里对等端行为简单且**协议中立**）；
3. ⛔ **不得说「由 SSP 生成了插件代码」** —— 交付物 = **1 个引擎类型 + 1 张 `event_map`**。

**新增 `SYN-D2b` 待裁（若 (a) 遇阻）**：若某条**跨边界流**的载荷**无法判别**其对应 SSP 事件 ⇒ 该流的事件映射不可声明 ⇒ **收窄 E2E 的事件集**（⛔ 不得引入条件分支表达 —— 那是 DSL，撞 `ADR-CEP-24` 决策 1.3 的排除项，须先改 ADR）。

---

## ③ `SYN-D3` —— 必达-6 的产出者与 metric 键义

### 事实

| # | 事实 | 锚点 |
|:--:|---|---|
| 1 | `src/main.cpp` 产 `topology.dot` + `output/stats_stream.jsonl`；`--cycles <N>` 是**循环上界**（`sim_cycles`）⇒ `total_cycles` = **回显**，非模型测得 | `src/main.cpp` |
| 2 | 4 件套今天的产出者 = **Catch2 装置**；`main.cpp` **不产** `metrics.json` | `cep_experiment_run.sh` |
| 3 | ⭐ `ADR-CEP-06:57` 定义 `total_transactions` = 「**完成事务总数**」；`transactions_per_cycle` = 「吞吐（txn/cycle）」| `ADR-CEP-06` 决策 2.1 |
| 4 | 仓内现成计数 = **flit 级**（`flits_received()`）⇒ **不等于**「完成事务数」 | `test/test_cep_mesh_e2e.cc` |
| 5 | `metrics.schema.json` 的 13 必纳键 each = `oneOf(number, const "not-collected")`；`additionalProperties: true`（附加键合法）| 该 schema |
| 6 | 档 0 的既有写法：13 键 `not-collected` + `_measured: []` + `_not_collected`（**per-metric** 原因）+ `verification_mode` / `verification_scope` | `test_cep_ssp_experiment_emit.cc` |
| 7 | `ADR-CEP-20` 决策 6：⛔ 档 0 冒充满档 · ⛔ 跨档聚合；`ADR-CEP-06` SU#1 §②：「实测 0」与「未测量」须**数据层**区分 | 两 ADR |

### 裁定：扩 `src/main.cpp`（`--experiment-dir`）+ **键义分离**

| 键 | 取值 | 理由 |
|---|---|---|
| `total_cycles` | **实测**（仿真 tick 数）| 事实 1：它是**输入回显**，但确实是「仿真总周期数」⇒ 可写；⚠️ `verification_scope` 须注记「= 仿真 tick 数，**非**模型测得延迟」|
| `total_transactions` | **`"not-collected"`** | 事实 3/4：flit 计数 ≠ 「完成事务总数」⇒ ⛔ **不得**用 flit 冒充（首版写错的正是这条）|
| `transactions_per_cycle` | **`"not-collected"`** | 由上一个数派生 ⇒ 同上；且零时序下**无定义** |
| 5 个延迟分位 + `coherence_stalls` / `collective_stalls` / `directory_misses` / `deadlock_violations` / `memory_violations` | **`"not-collected"`** | 无采集链路（零时序）|
| ⭐ **新增 `protocol_path_msgs`**（附加键）| **实测**（协议路径收发计数，来自 `--stream-stats` 或新增汇总）| 承载 objective 必达-6 的「**收发计数 > 0**」—— 它**不是** `total_transactions` |

⇒ **`_measured` = `["total_cycles", "protocol_path_msgs"]`** · `_not_collected` 逐个注原因 · `verification_scope` **逐项点名**实测面。
⇒ **混档不违反决策 6**（理由同 v1，且被 oracle 认可）：决策 6 禁的是「把不同档结论**合并成更强结论**」；逐 metric 分离 + 两表分离 + scope 点名，正是 `ADR-CEP-06 SU#1 §②` 要求的**数据层区分**。
⇒ ⛔ **档位不得升级**：`simulation_mode = "functional"`；scope ⛔ 不含「时序 / 协议语义已验证」。

**4 件套的分工（⚠️ 别让 `main.cpp` 承担 HDF5）**：`main.cpp` 只产 `simulation_config.json` + `metrics.json`；`trace.h5` 由既有 `emit_trace`、`report.html` 由 `tools/render_report.py` ⇒ 全部由 **wrapper `scripts/cep/ssp_e2e_run.sh`** 串起（⛔ 不在 C++ 里塞 h5py）。

**登记义务**：`test/cep_e2e_runs.jsonl` 恰一条 · `test/cep_e2e_run_tiers.json` 的 `evidence_scope` 含档位词 · ⚠️ 仅当宣称「拓扑级全绿」才需 `docs/architecture/07-*.md` 新 SU（**冻结面** ⇒ 五步链）。

---

## ④ Verification（前瞻判据 · 可勾选）

### `SYN-D1`
- [ ] **V-D1-1** `cep.ssps` **四形态**（文件 / **目录** / 内联 / 缺省）各有正例；**目录形态**的 9 条规则各有反例（逃逸 / symlink / 非 std-user 子目录 / 根级 `.json` / 空目录 ⇒ **全红**）。
- [ ] **V-D1-2** `configs/cep/std/*.json` 的 glob **匹配数 > 0** 且**逐件**在 manifest；`user/*.json` **全部不在**；`configs/cep/` 根级 `.json` = **0**。
- [ ] **V-D1-3** 跨文件 `id` 重复 ⇒ **红**（固定签名）。
- [ ] **V-D1-4** `std/` 文件带 `source: user_defined` ⇒ 红；`user/` 文件**缺**该字段 ⇒ 红（与 `[IAG-10]` 同源）。
- [ ] **V-D1-5** `cep_iag_gate_reconcile_check.sh` 的 **C6**：生成的示例拓扑**已登记**（⛔ 不是躲进子目录）。
- [ ] **V-D1-6** **16 处**消费者全部迁移（含 `parse_registered_ssp_ids` 改调 loader API + `cep_ssp_check.sh` 的 D-2/D-3/A-9），既有 SSP 判据（E1~E16 · V-24-2 · `[IAG-09]/[IAG-10]`）**零回归**。

### `SYN-D2`
- [ ] **V-D2-1** 通用引擎实现**全部 10 条**纯虚；E2E 只**激活 5 条**跨边界流（其余 5 条记账/空实现且有注释）。
- [ ] **V-D2-2** **私有事件**缺 `event_map` ⇒ 红（fail-closed）；`Cap/Grow/Prune/Report` **不要求** `event_map`（由 perm 投影承担）。
- [ ] **V-D2-3** `event_map` 支持**序列**（MESIF E-4 型）与**空**（E-3 型）两种形态。
- [ ] **V-D2-4** **改 SSP 一格 ⇒ 引擎行为变**（判别力；⛔ 只验「同输入同结果」不算）。
- [ ] **V-D2-5** 引擎只注册**一次**（`REGISTER_MODULE` 计数 = 1）；多 SSP 由 `params` 选择。

### `SYN-D3`
- [ ] **V-D3-1** `cpptlm_sim <config> --experiment-dir <dir>` 产 `simulation_config.json` + `metrics.json`，且**通过 `metrics.schema.json`**。
- [ ] **V-D3-2** `total_transactions` / `transactions_per_cycle` = `"not-collected"`；**`protocol_path_msgs` = 实测 > 0**（⛔ 不得用 flit 计数冒充前者）。
- [ ] **V-D3-3** `_measured` / `_not_collected` 两表分离 + `verification_scope` **逐项点名**；`total_cycles` 的 scope 注记「tick 数，非模型测得延迟」。
- [ ] **V-D3-4** 档位未升级（`simulation_mode == "functional"`；scope ⛔ 不含时序/语义已验证类词）。
- [ ] **V-D3-5** `e2e_runs.jsonl` / `run_tiers.json` 登记齐备（零 orphan）；⛔ 未宣称拓扑级全绿（否则须先落 `07 号` SU）。

---

## ⑤ 边界

- ⛔ 不改 `ADR-CEP-00` 决策 1（权威分层）· `ADR-CEP-24` 决策 1.3/2/2.3（含「⛔ 无 DSL」排除项）· `ADR-CEP-18` 决策 4 · `ADR-CEP-12` 裁决①（派生副本 + 逐字段严格）。
- ⛔ 不新增 invariant；⛔ 不占 KPI slot（本裁决是文档）。
- ⛔ **不宣称档位升级**：三份裁决的产物**全部停在档 0**（形态 + 引用闭环）。
- ⚠️ **登记的表达力边界**（进 objective §2 ⛔ Out of Scope）：完整 6 个手写引擎的响应 glue 不可声明表达 · 多状态机/证书式体裁不可表达 · 私有事件的判别位在当前载体上**部分缺失**。

**关联**：objective `obj-cep-ssp-driven-pipeline` §2/§4.2/§4.3/§4.4 · 台账 `Entry #563` · `ADR-CEP-24` / `-18` / `-12` / `-07` / `-00` / `-20` / `-06` · `ssp_loader.hh`（E1~E16）· `protocol_engine_base.hh` · `cep_coherence_bundles_tlm.hh` · `event_alphabet.hh` · `instance_assembly_loader.hh` · `experimental/metrics.schema.json`
