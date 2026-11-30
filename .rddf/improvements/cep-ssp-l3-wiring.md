---
name: cep-ssp-l3-wiring
priority: P1
phase: phase-10
category: core-impl
type: feature
主题: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
依赖: ADR-CEP-24, ADR-CEP-12, ADR-CEP-07A, cep-ssp-e2e-demo, cep-ssp-config-surface
来源: objective obj-cep-ssp-driven-pipeline 4.5 (SYN-4) + 用户裁决 2026-11-30 (F6 作用域 (b) + 形态选择) + metis 1 轮 (16 条处置见文末 metis 结论段)
生成时间: 2026-11-30
状态: "✅ **已归档**（2026-11-30 · change `cep-ssp-l3-wiring` → `openspec/changes/archive/2026-11-30-cep-ssp-l3-wiring/` · 台账 Entry #576（立项）→ #577（归档 + 五步链 hash 变更 1）· verifier 19/19 AC pass）"
roadmap_ref:
  project_id: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
  phase: phase-10
---

# cep-ssp-l3-wiring

**主题**: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
**优先级**: P1 | **来源**: objective `obj-cep-ssp-driven-pipeline` §4.5（SYN-4 · 前置 3）+ 用户 2 项裁决（2026-11-30）
**阶段**: phase-10 | **分类**: core-impl | **类型**: feature

> **spec-delta 声明**（per D3 契约 · 载体 = 粗体头行）：本 change 给既有 capability `cep-ssp-runtime` **新增** 2 条 requirement ⇒ `added`（⛔ 非 `modified` ⇒ 无既有场景名需保留）⇒ 落点 `openspec/changes/cep-ssp-l3-wiring/specs/cep-ssp-runtime/spec.md`。

**delta**: added cep-ssp-runtime

**语义要求**: cep-ssp-runtime-l3-consumption | 用户自定义 SSP 声明 SHALL 在**生产装配路径**上被真实消费：装配方 SHALL 依据引擎的 `params.ssp_id` 与桥实例 `protocol_version` 的 `user:<ssp-id>` 解析结果，注入 SSP 声明面与事件映射；注入失败 SHALL fail-closed（固定红因签名）并判红。⛔ 注入作用域 SHALL 限定为 **user-defined** 实例 ⇒ 既有 6 协议与 repo-derived SSP 零行为变更。 | 生产接线：user-defined SSP 实例被真实消费 | 装配一条绑定 user-defined SSP 实例的拓扑，其中引擎的 `params.ssp_id` 与该实例的 `user:<ssp-id>` 一致，且 `event_map_ref` 指向的映射文件已登记该 `ssp_id` | 装配方 SHALL 调用 `set_ssp_tables()` 完成注入且引擎 `ready()` 为真；SHALL NOT 出现「参数被静默忽略而配置仍为绿」的状态 ;; cep-ssp-runtime-l3-exit-classes | 运行期出口 SHALL 在数据层**逐类可分**：未注入 / 整条 flow 未声明 / 空事件序列 / 不在 L3 作用域，四类各有独立计数且两两不重合。⛔ 洞命中 SHALL 是**唯一**违例族；⛔ 静态不可达分支 SHALL NOT 配族计数。 | 四类出口逐类可分 | 分别构造未注入、flow 未声明、空事件序列、不在作用域四种情形 | 四类计数 SHALL 分别递增且互不混淆；洞命中计数 SHALL 与其它计数分属不同族

> **本 change = SYN-4 的 S1（机制侧最小闭环）**。经 metis 1 轮建议**拆为两个 change**：
> **S1 = 本文件**（准入 + param 声明 + 装配方注入 + 出口计数 + 载体 + 一条命令 · **零冻结面变更**）
> **S2 = `cep-ssp-l3-judgeability`**（产物层判定面上抛 · `judgeability` 三载体 · 冻结面五步链 · spec 增量 · 文档 · **待 S1 归档后立项**）。
> ⇒ 拆分理由：**S1 不触任何冻结面** ⇒ 不会被五步链阻塞 ⇒ 「SSP 被生产消费」这一能力**可独立验收**。
> ⚠️ **L3「达成」的判定仍需 S1 + S2 都完成**（per `ADR-CEP-24` SU#9 的三条准入条件）⇒ 本 change 收口时 ⛔ **不得**宣称 L3 已达成。

## 架构依据

| 依据 | 内容 |
|---|---|
| objective `obj-cep-ssp-driven-pipeline` §4.5 | SYN-4 = SSP 运行期消费（L3）。前置 1/2（架构裁决）已由台账 Entry **#575**（`ADR-CEP-24` SU#9）与 Entry **#573**（`ADR-CEP-06` SU#13）落地 ⇒ **实施硬门已解除**；⛔ 前置 3（`event_map` 逐条转写 + 形态选择）= **本 change 的立项内容** |
| `ADR-CEP-24` SU 第八则 | 三落点 **L1 生成期洞检** / **L2 机制可运行** / **L3 生产接线**；**L3 ⟹ L2 · L2 ⇏ L3** ⇒ ⛔ 不得再以「子项 1.2 要求可执行」推进 L3 |
| `ADR-CEP-24` SU#9（Entry #575） | **L3 的三条准入条件**：V-24-18（无静默路径）/ V-24-19（违例族 + 归口）/ V-24-20（`可判性 × 档位` 两正交轴）。⚠️ **V-24-19 的产物面部分 = S2** ⇒ 本 change 只交付**引擎侧**分族与出口计数 |
| `ADR-CEP-24` 决策 6.2（**F7**） | 「逐格相等」判据对**无手写孪生件**的 user-defined SSP **永不成立** ⇒ **F7 仍挂** ⇒ ⛔ 本 change 不改 6.2、不宣称 V-24-2 全闭 |
| `ADR-CEP-20` 决策 6 | 档位纪律：**L3 落地不自动升档** ⇒ 本 change 只登记档 0 |
| `ADR-CEP-12` §11 | 实例级权威分区：user-defined 实例走**独立**声明源（`configs/cep_instances/`）⇒ ⛔ 本 change 不动 `include/tlm/cep/protocol_instances.json`（ArchForge 派生副本）|
| `ADR-CEP-07A` SU 2026-11-26（例外集） | 协议标识符**仅**允许出现在 ① ProtocolEngine 插件内部 · ② capability schema 的数据值 · ③ **SSP 声明面数据文件**；通用层一律禁止。⇒ 本 change 的 user 事件映射**必须**落在 ③ 或 ③ 的**同族新件** ⇒ ⛔ 不落 `include/tlm/cep/`（那是通用层，见「event_map 落点」条）|
| **用户裁决 ①（2026-11-30 · Entry #572）** | F6① **L3 作用域 = (b) 扩到 user-defined 生产路径** ⇒ ⛔ 不选 (c) 扩既有 6 协议 · ⛔ 不选 (e) 删手写面 |
| **用户裁决 ②（2026-11-30）** | **形态 = `SspDrivenProtocolEngine` 自身**接受 `params.ssp_id` / `params.event_map_ref` ⇒ 与既有 6 引擎同型 ⇒ **零新模块类型** |
| **本仓实测（2026-11-30 勘察 · 13 条）** | ① `configs/cep_ssp_soc_minimal.json` **已是 L3 形态**（2 × `SspDrivenProtocolEngine` + `params.ssp_id` + `params.event_map_ref`），但 `cpptlm_sim configs/cep_ssp_soc_minimal.json --cycles 5` **rc=0** ⇒ ⛔ 不是因为接线对，而是**参数被静默忽略** ② `SspDrivenProtocolEngine` **不在** `include/core/param_admission.hh` 准入表 ⇒ `SimObject::enforce_param_contract()` 提前 return（`include/core/sim_object.hh:521-522`）⇒ 未知键检查不生效 ⇒ `ssp_id` / `event_map_ref` **既不报错也不被消费** ③ `set_ssp_tables()` 全仓**生产调用方 = 0**（仅 `test/test_cep_ssp_driven_engine.cc:137`）④ `include/tlm/cep/ssp_event_maps.json` 的 `maps: {}` ⇒ 注入必 `SSPENG-01` ⇒ `ready() == false` ⑤ `SspDrivenProtocolEngine` **无** `set_config` / `on_config_loaded` 覆写 ⇒ 「读取即声明」机制零参与 ⑥ `ModuleFactory::instantiateAll` 跨 `:156`~`:1554`（Step 0.26 IAG 执行臂 `:218-246` 与 Step 7.5 桥绑定步 `:1047-1079` / `:1108-1142` **同函数** ⇒ 可跨步传递）；⚠️ **但 `iag_inputs` 是 Step 0.26 的 `if` 块内局部变量 ⇒ `ssps_doc` 到 Step 7.5 已失效**；桥绑定步的 `decl` = `parse_channel_declaration_from_config(final_config)`（`:979-980` ⇒ **尊重** `cep.protocol_instances`）⑦ 既有 6 引擎**全部**是「引擎即模块类型」（`include/chstream_register.hh:127-169`）⇒ 零新模块类型 ⑧ 判定面现状：`include/tlm/cep/e2e_metrics.hh:167-168` 只写 `verification_mode` / `verification_scope`；**`:138` 的 sink 谓词 = `has_driver && has_responder && user_defined_bound`** ⇒ ⛔ 载体若不含 `StubCacheEndpointTLM` + `CohIfResponderTLM` + user-defined 桥 ⇒ sink 走 `absent` 分支、`judgeability` 永不产出（⇒ S2 的载体约束）⑨ `include/tlm/cep/ssp_event_maps.json` 与 `include/tlm/cep/ssp_event_maps.schema.json` **均不在** `FROZEN_GLOBS`；而 `experimental/metrics.schema.json` / `tools/render_report.py` / `tools/run_sweep.py` / `tools/ab_compare.py` / `openspec/specs/cep-*/spec.md` **在**冻结面 ⇒ **S2 必触五步链 · S1 零冻结面** ⑩ `SYN-D2b` **待裁**（architect）⇒ 本 change ⛔ 不预判 ⑪ ⭐ **`DeclaredInstance` 不解析 `protocol_version`**（`include/tlm/cep/channel_dependency_graph.hh:229-245` 结构 + `:278-285` 解析函数）⇒ 注入点拿不到实例的 `user:<ssp-id>` ⇒ 须**先补该字段 + 解析行**（⛔ schema 侧**零变更**：`include/tlm/cep/protocol_instance.schema.json` **已 `required`** 该键 ⇒ **不触**五步链）⑫ ⭐ **`configs/cep_ssp_soc_minimal.json` 的 `ssp_id` 是 `mesif_ssp` · 实例 `mesif` 的 `protocol_version` 是 `"mesif-1.0"` ⇒ 非 `user:` 形态** ⇒ 若注入不限定作用域，该 config 会因 `event_map` 无 `mesif_ssp` 条目而 `SSPENG-01` **由绿转红** ⇒ ⇒ 注入作用域**必须**限定为 user-defined ⑬ ⭐ **`configs/cep_templates/minimal_ssp_soc.template.json` 的两个引擎是 `"params": {}`** ⇒ 该 `"params"` 是**生成器填充位**（⛔ 模板**不得**预填 `ssp_id` / `event_map_ref`，per `[GEN-04]`）⇒ **模板零变更**；**生成物** `configs/cep_ssp_soc_minimal.json` 已含两键 ⇒ 准入后仍绿 ⇒ 仓内**零连带红面**|
| metis（2026-11-30 · 1 轮 · 16 条）| **16 条逐条处置见文末「metis 结论」段**（含 2 条**不采纳**并写明理由）|

## 范围

**In Scope（6 项任务 · 零冻结面）**

| # | 改动 | 说明 |
|:--:|---|---|
| **T4.0** | ⭐ **引擎 param 声明（读取即声明）+ 准入表登记** | `SspDrivenProtocolEngine` 覆写 `on_config_loaded()`：`load_param("ssp_id", ssp_id_)` + `load_param("event_map_ref", event_map_ref_)`；`include/core/param_admission.hh` 加 `"SspDrivenProtocolEngine"`。⇒ **消除「静默零效」**：写错键名 ⇒ 装配期红 |
| **T4.1** | ⭐ **装配方注入点（生产接线）** | `src/core/module_factory.cc`：① `ssps_doc` **提升为函数作用域** ② 桥绑定步（Step 7.5）注入 —— **触发条件 = 桥的 `protocol_instance` 解析为 user-defined 且其 `protocol_version` 形态为 `user:<ssp-id>`** ⇒ 引擎 `params.ssp_id` 必须与该 `<ssp-id>` **一致**（不一致 ⇒ **装配期红**）⇒ 读 `event_map_ref` 指向的 JSON ⇒ `set_ssp_tables(ssps_doc, event_map_doc, ssp_id)` ⇒ **失败 ⇒ 装配期硬错**（固定红因签名）③ **非 user-defined 桥 ⇒ 不注入**（⛔ 不红 · ⛔ 但**可观测**）④ `include/tlm/cep/channel_dependency_graph.hh`：`DeclaredInstance` 补 `protocol_version` 字段 + 解析行（**schema 零变更**）|
| **T4.2** | ⭐ **user 事件映射落点 + 逐条声明** | **新目录 `configs/cep_event_maps/user/`**（免授权区 · 与 `configs/cep/user/` 同构 · **不被** `ssp_config_surface` 当声明件扫描 ⇒ 不触 SSPCFG-02/06/11）· 落 `mesh_cap_ssp.events.json`（`cep-ssp-event-maps/v1`）⇒ `event_map_ref` 指向它。⛔ **`include/tlm/cep/ssp_event_maps.json` 零改动**（⇒ `ADR-CEP-07A` 例外集口径**不破**、铁律 2 **零改动**）⇒ ⛔ 不落 `configs/cep/user/`（该目录每件必须是**完整 SSP 声明文档** ⇒ 放映射件会被声明面解析器当声明件 ⇒ 红）|
| **T4.3** | ⭐ **出口在数据层逐类可分（V-24-18 引擎侧）** | 引擎暴露可读计数：① `not_injected()`（user 形态却未注入 = **接线错误**）② `flow_undeclared()`（整条 flow 未声明 = **声明面事实** ⇒ **可达**）③ `empty_sequence()`（空事件序列 = **合法 no-op**）④ **不在 L3 作用域**（非 user-defined 桥 ⇒ **不红**、**不静默**）。⚠️ ⛔ **不设 `internal_errors_` 族计数**（`:235` / `:250` 在引擎路径下**静态不可达** · per `ADR-CEP-24` AC-2「⛔ 不得为其配族计数」）⇒ 改为**静态断言 + 诊断字段**（非族计数）|
| **T4.4** | **L3 最小载体 + 一条命令** | 新模板 `configs/cep_templates/ssp_l3_minimal.template.json`（**3 模块**：`w`=`StubCacheEndpointTLM` + `ssp0`=`SspDrivenProtocolEngine` + `home`=`CohIfResponderTLM` · ⭐ **照 `configs/cep_chi_rnf_e2e_b.json` 的同型形态**：引擎进桥的 `modules`、走 `ssp0.0 → home.1` 的观测连接）+ 生成物 `configs/cep_ssp_l3_minimal.json`（+ `.provenance.json`）+ `scripts/cep/ssp_l3_run.sh`（一条命令：生成 → 洞检 → 仿真器 → 4 件套 → 断言）。⚠️ **不新建第三族拓扑**：⛔ 不改 `configs/cep_ssp_e2e.json`（SYN-3 入库交付物 · 6 模块 mesh）· ⛔ 不改 `configs/cep_ssp_soc_minimal.json`（SYN-2 入库交付物 · 2 引擎对）|
| **T4.5** | **反向 fixture + 文档** | 反向 fixture 4 条（未注入 / flow 未声明 / 空事件序列 / 载荷越界**静态断言**）逐类可分（断言**计数与归因**，⛔ 不断言 rc≠0）；文档：**扩** `docs/guide/cep-ssp-e2e-demo.md` 一节（⛔ **不新建** guide · 降同步面）+ `configs/AGENTS.md` 子目录表 + `scripts/README.md` 脚本表 + `docs/REPO-MAP.md` + `include/tlm/cep/AGENTS.md`（文件索引 + `ssp_event_maps.json` 的 `_note` 说明「本文件只承载 repo-derived 条目」）|

**Out of Scope**

- ⛔ **产物层判定面上抛**（`judgeability` 三载体 + `experimental/metrics.schema.json` + `tools/render_report.py` / `run_sweep.py` / `ab_compare.py` + spec 增量 + **冻结面五步链**）⇒ **S2**（`cep-ssp-l3-judgeability` · 待 S1 归档后立项）
- ⛔ **时序 / hop / 消息级延迟**（属 S2 · `ADR-CEP-25` · 待起草）
- ⛔ **F7**（`ADR-CEP-24` 决策 6.2 对无手写孪生件的 SSP 不可满足）⇒ 另裁
- ⛔ **`SYN-D2b`**（跨边界流载荷若无法判别其 SSP 事件 ⇒ 收窄 E2E 事件集）⇒ architect 待裁
- ⛔ **扩到既有 6 协议**（用户裁决 F6① = (b)）· ⛔ **删手写面**（F6①）
- ⛔ **档位升档**（L3 落地**不自动**升档）
- ⛔ **协议语义正确性 / perm 投影正确性**（`ssp_interpreter` 既有职责）
- ⛔ **新协议语义设计**（`mesh_cap_ssp` 的 3 态能力机语义已在 SYN-3 定型）
- ⛔ **改 `configs/cep/std/*`**（M1 冻结面）· ⛔ **改 `include/tlm/cep/ssp_event_maps.json`** · ⛔ **改 `include/tlm/cep/ssp_event_maps.schema.json`**
- ⛔ **`include/tlm/cep/protocol_instance.schema.json`**（冻结面 · 本 change 对它**零变更**）

## Why

**用户承诺（今天兑现不了的那一句）**：用户 2026-11-30 裁决「把 SSP 真的接上生产」，但今天**接线是零**：

> `params.ssp_id` 写在 config 里、config 加载**是绿的**、引擎**却什么都没做** —— 因为没人读这两个键。绿不是因为对，是因为**没人管**。

这比「红」更危险：`configs/cep_ssp_soc_minimal.json` 绿着跑完 300 cycles，任何人看 `git log` 都会以为「SSP 驱动的 SoC 已经跑通了」。实际上 `set_ssp_tables()` 的生产调用方是 **0**，引擎 `ready() == false`，SSP 在运行期**零消费者** —— 与 SYN-3 交付时的诚实声明**完全一致**，但多了一层「参数被静默吞掉」的假绿面。

**为什么必须先补 param 声明 + 准入**：准入表是本仓「未知键 ⇒ 装配期红」的唯一闸（`include/core/sim_object.hh:521-522`）。`SspDrivenProtocolEngine` 不在表内 ⇒ 未知键检查**整体不生效** ⇒ 写错键名、漏注入、拼错 `ssp_id` **全部静默**。补准入 = 把这条通道从「静默零效」变成「fail-closed」，这是 L3 的**第一块硬前置**。

**为什么载体必须是 3 模块**：`cep_e2e` sink 的谓词（`include/tlm/cep/e2e_metrics.hh:138`）= `has_driver && has_responder && user_defined_bound` ⇒ 载体若只有 2 个引擎 ⇒ sink 走 `absent` ⇒ S2 的 `judgeability` 永不产出。`configs/cep_chi_rnf_e2e_b.json` 已给出同型先例（`w` + 引擎 + `home` 三模块 + 引擎进桥 `modules` + 一条观测连接）⇒ **照抄形态，不造第三族拓扑**。

**为什么边界清晰**：本 change 交付「**SSP 声明被运行期真实消费**」+「**出口逐类可分（引擎侧）**」两件事。它**不**交付产物层判定面（S2）、**不**交付协议语义正确性、**不**交付时序、**不**升档。档位仍是档 0。

## What Changes

1. **`include/tlm/cep/ssp_driven_protocol_engine.hh`**：`on_config_loaded()` 覆写 + `load_param` 两个键；4 个出口计数（`not_injected_` / `flow_undeclared_` / `empty_sequence_` / `out_of_scope_`）+ 洞命中计数 `violations_`（⛔ **不**加 `internal_errors_` 族计数）；`on_address_resolve` 的 `coherent = true` 改为**有依据才为 true**。
   - **为什么不改 `set_ssp_tables` 签名**：既有签名 `(doc, event_map_doc, ssp_id, err_out)` 已是测试面 ⇒ ⛔ 不改（零回归）。
2. **`include/core/param_admission.hh`**：加 `"SspDrivenProtocolEngine"`（⛔ 准入后该类型**无 params 也必须加载一次** —— `src/core/module_factory.cc:455-462`）。
3. **`include/tlm/cep/channel_dependency_graph.hh`**：`DeclaredInstance` 补 `protocol_version` 字段 + `parse_declared_instance` 补 1 行解析（⛔ **schema 零变更**）。
4. **`src/core/module_factory.cc`**：① `ssps_doc` **提升为函数作用域** ② 桥绑定步增 SSP 注入（触发条件 = 桥实例 user-defined + `user:<ssp-id>` + 引擎 `params.ssp_id` 一致）+ fail-closed ③ 非 user-defined 桥 ⇒ 显式跳过并记日志（⛔ 不红、⛔ 不静默）。
   - **为什么不新增装配阶段**：`instantiateAll` 跨 `:156`~`:1554` ⇒ Step 0.26 与 Step 7.5 同函数 ⇒ 复用既有上下文 ⇒ **零新阶段、零二次读盘、零双实现**。
5. **`configs/cep_event_maps/user/mesh_cap_ssp.events.json`**（新）：`cep-ssp-event-maps/v1` + `maps["mesh_cap_ssp"]` 的 flow 键集 = 载荷域全组合；⛔ 未声明的 flow **允许缺席**（⇒ 计 `flow_undeclared`）。
   - **为什么落新目录**：① 免授权区（与 `configs/cep/user/` 同构）⇒ 用户自持，⛔ 不把用户输入变成仓库权威 ② **不被** `ssp_config_surface` 当声明件扫描 ⇒ 不触 SSPCFG-02/06/11 ③ `include/tlm/cep/` 是**通用层** ⇒ 落那里会破 `ADR-CEP-07A` 例外集口径 ⇒ ⛔ 不落 ④ schema 复用 `cep-ssp-event-maps/v1` ⇒ **零 schema 变更**、零新 schema 文件。
6. **载体 + 一条命令**：`configs/cep_templates/ssp_l3_minimal.template.json` + `configs/cep_ssp_l3_minimal.json`（+ provenance）+ `scripts/cep/ssp_l3_run.sh`。
7. **反向 fixture 4 条** + **文档**（扩 `docs/guide/cep-ssp-e2e-demo.md` 一节 · `configs/AGENTS.md` · `scripts/README.md` · `docs/REPO-MAP.md` · `include/tlm/cep/AGENTS.md`）。

## Acceptance

- [ ] **消除静默零效（硬前置）**：`SspDrivenProtocolEngine` 在 `include/core/param_admission.hh` 准入表内 ⇒ 写错键名 ⇒ 装配期**红**（⛔ 不再绿着不干活）
- [ ] **准入连带面 · 逐件写死**：`configs/cep_templates/minimal_ssp_soc.template.json` 的两个引擎是 `"params": {}` —— 这是**生成器填充位**（⛔ 模板**不得**预填 `ssp_id` / `event_map_ref`，per `[GEN-04]`）⇒ **模板零变更**；生成物 `configs/cep_ssp_soc_minimal.json` **已含** `params.ssp_id` / `params.event_map_ref` ⇒ `ssp_id` 必填**满足** ⇒ 断言 `cpptlm_sim configs/cep_ssp_soc_minimal.json --cycles 5` **rc=0**（该 config 是「准入 + 作用域限定」的**零回归守护**）
- [ ] **注入触发条件可判定**：**仅**当桥的 `protocol_instance` 解析为 user-defined 且 `protocol_version` 形态为 `user:<ssp-id>` 时注入 ⇒ `configs/cep_ssp_soc_minimal.json`（实例 `mesif` · `"mesif-1.0"`）**不注入** ⇒ **零行为变更**（若注入 ⇒ `SSPENG-01` ⇒ 由绿转红 ⇒ 本 AC 是该回归的守护）
- [ ] **跨一致性**：`params.ssp_id` 与桥实例 `user:<ssp-id>` 不一致 ⇒ **装配期红**（⛔ 防「桥绑 A、引擎跑 B」）；⚠️ **前提** = `DeclaredInstance` 已补 `protocol_version` 字段 + 解析行
- [ ] **注入 fail-closed（按签名）**：`event_map_ref` 指向的文件不可读 / 畸形 / `ssp_id` 未登记 / `event_map` 未登记该 ssp_id ⇒ **装配期红**且命中**固定红因签名**（`SSPENG-01` / `SSPENG-04`，⛔ 不断言 rc≠0）
- [ ] **路径解析基准写死**：路径类参数（`event_map_ref`）的解析基准与 `load_instance_assembly_inputs` **一致**（相对 **CWD**）⇒ 断言同一文件在两种基准下**行为可区分**（⛔ 不得出现两套口径）
- [ ] **路径边界 fail-closed**：空串 / 指向目录 / 指向不存在文件 ⇒ **归因为参数面错误**（⛔ 不得归到 `SSPENG-01` 之类协议码上）
- [ ] **`event_map` 形态合规**：`maps["mesh_cap_ssp"]` 的 flow **键集 = 载荷域全组合**（request/completion = 4 键 · snoop = 3 键 · snoop_resp = 20 键 · writeback = 2 键）；⛔ 无通配符 / ⛔ 无默认分支；引用的事件名 ⊆ `mesh_cap_ssp` 的 events；**未声明的 flow 允许缺席**
- [ ] **出口逐类可分（反向 fixture ×4 + 静态断言 ×1）**：① 未注入 ⇒ `not_injected()` ≥ 1 ② 整条 flow 未声明 ⇒ `flow_undeclared()` ≥ 1（**per-call 计数**）③ 空事件序列 ⇒ `empty_sequence()` ≥ 1 ④ **不在作用域** ⇒ `out_of_scope()` ≥ 1 且**不红** ⇒ 4 类**两两不重合** ⇒ 计数可分别断言；⑤ **载荷越界分支静态断言**：`:235` / `:250` 分支**存在**且计数**恒 0**（per `ADR-CEP-24` AC-2「⛔ 不得为不可达分支配族计数」）⇒ ⛔ **不设**该族计数
- [ ] **洞命中族唯一**：洞命中计数 = 解释器 `violation_count`（**唯一**族）⇒ 断言它与其它计数**不混计**
- [ ] **多引擎状态独立**：2 个引擎实例共享同一 `ssp_id` ⇒ `state_of()` **互不影响**（`state_` 是实例成员）⇒ 断言其一推进后另一不变
- [ ] **判别力 · 单元级**：同一 event_map 下两份 SSP（**仅** `transition` 目标态不同）⇒ 引擎 `state_of()` 的推进结果**必变**；同一份输入两次 ⇒ 相同（落在 `test/test_cep_ssp_driven_engine.cc`）
- [ ] **判别力 · 端到端级**：L3 载体的 `cep.ssps` 指向**哪份** SSP、`event_map_ref` 指向**哪份**映射，必须在载体与文档中**写死**；「改一格」用 **scratch 目录形态**（SYN-1 第四形态）指向改过的拷贝 ⇒ 端到端行为随之变化 ⇒ ⛔ **零写盘**（⛔ 不改入库的 `configs/cep/user/mesh_cap_ssp.json`）
- [ ] **载体满足 sink 谓词**：L3 载体含 `StubCacheEndpointTLM` + `CohIfResponderTLM` + user-defined 桥 ⇒ `cep_e2e` sink **不**走 `absent` 分支（断言产物**不含** `cep_e2e_device: absent`）
- [ ] **一条命令**：`bash scripts/cep/ssp_l3_run.sh --run` 从零跑完「生成 → 洞检 → 仿真器 → 4 件套 → 断言」，⛔ 无手工步骤；`--verify-committed` 零写盘复查；`--reproduce` scratch 重跑 + **字节相同**
- [ ] **4 件套齐备**：`simulation_config.json` + `metrics.json`（仿真器）+ `trace.h5`（脚本补）+ `report.html`（`render_report.py`）；`render_report.py <dir> --check` rc=0
- [ ] **零回归**：`[cep]` 全绿 · `ctest` 全绿 · `scripts/test/cep_*.sh` 全绿 · `cep_freeze_check.sh` 无参 rc=0（⇒ **本 change 零冻结面变更** ⇒ `artifact_count` 与 `globs` **不变**）· `agents_md_lint.py --all --strict` rc=0 · `docs_sync_check.sh --strict` rc=0 · `openspec validate --strict` valid
- [ ] **零冻结面（本 change 的自证）**：`git diff --name-only` 与 `FROZEN_GLOBS` **无交集**（可机判）⇒ ⛔ 若有交集 ⇒ 本 change 越界 ⇒ 须拆到 S2
- [ ] **表述纪律零禁词**（可机判，只扫产物文件）：⛔「协议语义已验证」「时序已建」「支持任意协议」「即插即用」「引擎开箱可用」「已升档」「闭合了仿真回环」「L3 已闭环」「L3 已达成」· ⛔ **`judged` 不得被读成「通过/一致」**（本 change 尚不写该键 ⇒ 表述纪律同样覆盖「可判 ≠ 通过」）

## Capabilities

- **SSP 第一次在运行期被真实消费**：改 SSP 一格 ⇒ 引擎行为随之变化（判别力可机判）⇒ 从「能声明」到「能跑」的最后一跳（**S1 侧**）闭合
- **「静默零效」被消灭**：参数未被消费 ⇒ 装配期红 ⇒ 用户写错 SSP 配置**当场可见**，而不是跑完 300 cycles 才发现什么都没发生
- **故障归因不靠猜**：四类出口各有独立计数 ⇒ 「没注入 / 没声明 / 空序列 / 不在作用域」当场可分
- **用户自持映射**：user 事件映射落**免授权区** ⇒ 用户协议的事件语义**不进仓库权威面** ⇒ 与 F7 的缺口性质分离

## Impact

| 面 | 影响 |
|---|---|
| **新增文件** | `configs/cep_event_maps/user/mesh_cap_ssp.events.json` · `configs/cep_templates/ssp_l3_minimal.template.json` · `configs/cep_ssp_l3_minimal.json`（+ `.provenance.json`）· `scripts/cep/ssp_l3_run.sh` |
| **修改文件** | `include/tlm/cep/ssp_driven_protocol_engine.hh` · `include/core/param_admission.hh` · `include/tlm/cep/channel_dependency_graph.hh` · `src/core/module_factory.cc` · `include/tlm/cep/AGENTS.md` · `configs/AGENTS.md` · `scripts/README.md` · `docs/REPO-MAP.md` · `docs/guide/cep-ssp-e2e-demo.md`（扩一节）· `scripts/test/cep_ssp_runtime_check.sh`（扩 A-7）|
| **冻结面** | **零变更**（⇒ **不触五步链**；`artifact_count` 与 `globs` 不变）⇒ ⚠️ `include/tlm/cep/protocol_instance.schema.json` 在冻结面 ⇒ 本 change 对它**零变更**（只改 C++ 结构与解析）|
| **既有实现** | 6 手写引擎 / `CohIfBundle` / `ssp_interpreter` / `ssp_loader` 的判据（E1~E16 · V-24-2 · `[IAG-09]`/`[IAG-10]`）**零行为变更**；`SspDrivenProtocolEngine` 既有 5 个测试用例（`test/test_cep_ssp_driven_engine.cc`）**零回归**（⛔ `set_ssp_tables` 签名不改）；`cep_e2e` sink **零改动**（判定面上抛属 S2）|
| ⚠️ **准入连带面** | `SspDrivenProtocolEngine` 准入 ⇒ 该类型**无 params 也必须加载一次** ⇒ `params` 缺失时 `ssp_id` 为**必填** ⇒ ① `configs/cep_ssp_soc_minimal.json` **已写**两键 ⇒ 绿（且非 user 形态 ⇒ 不注入 ⇒ 零行为变更）② `configs/cep_templates/minimal_ssp_soc.template.json` 的 `"params": {}` 是**生成器填充位** ⇒ **模板零变更**、生成物已填 ⇒ 绿 ⇒ **仓内零连带红面**（新引入的 L3 载体 `configs/cep_ssp_l3_minimal.json` 由生成器填 ⇒ 绿）|
| ⚠️ **作用域限定的必要性** | 注入只对 user-defined 桥生效 ⇒ 若不限定，`configs/cep_ssp_soc_minimal.json` 会因 `event_map` 无 `mesif_ssp` 条目而 `SSPENG-01` **由绿转红**（⇒ 该 config 是「作用域限定」的**回归守护**）|
| ⚠️ **资源边界（登记，不解决）** | `state_` 是无界 `std::map<uint64_t,string>`（引擎实例成员）⇒ 大量地址访问会增长；本 change 的最小载体不测该面 ⇒ ⛔ 不在本 change 解决，仅登记 |
| ⚠️ **`flow_undeclared` 的 run 级污染** | 一次未声明 flow 的回调即可让该引擎的「可判性」为否 ⇒ run 级聚合口径（`judgeability`）属 **S2** ⇒ 本 change 只交付**引擎侧 per-call 计数** |
| ⚠️ **已知残留（本次不做，记录）** | ① **S2 的产物层判定面**（`judgeability` 三载体 + 冻结面五步链 + spec 增量）② **F7**（决策 6.2 对无手写孪生件不可满足）③ **`SYN-D2b`**（architect 待裁）④ **V-24-20**（`可判性 × 档位` 两正交轴 ⇒ 文档层 · 无独立机器闸 ⇒ 人工评审项）⑤ `tier` 字段载体（归 `ADR-CEP-20` backlog，未立项）|
| **表述纪律** | ✅ 可说「SSP 声明在运行期被真实消费（**S1 机制侧**）+ 四类出口逐类可分」；⛔ 不得说「L3 已达成 / 协议语义已验证 / 时序已建 / 支持任意协议 / 即插即用 / 引擎开箱可用 / 已升档 / 闭合了仿真回环」|

## metis 结论

> **metis 1 轮**（2026-11-30 · planner 固定审查者）· 输入 = objective §4.5 + 本仓 13 条实测事实 + 用户 2 项裁决 + 本 change 的 5 段设计草案。
> ⚠️ metis 输出是**材料**不是判据；下表「处置」= **本 change 的落点**（验收口径见 `## Acceptance`）。

| # | metis 分类 | 处置 | 落点 |
|:--:|---|---|---|
| 1 | **P0** · T4.1 的事实基础不成立（`ssps_doc` 是块内局部变量 + `DeclaredInstance` 无 `protocol_version`）| ✅ **采纳**（两条都改）：`ssps_doc` **提升函数作用域** + `DeclaredInstance` 补字段与解析行（⛔ schema 零变更）| 架构依据 ⑥⑪ + T4.1 + What Changes 3~4 |
| 2 | **P0** · 注入触发条件应为「桥实例解析为 user-defined」而非「`params.ssp_id` 非空」（否则 `cep_ssp_soc_minimal.json` 变红，与 T4.6 冲突）| ✅ **采纳**（并采纳其更严的触发条件：桥实例 user-defined **且** `protocol_version == user:<ssp_id>` **且** 引擎 `params.ssp_id` 一致 ⇒ 不一致红）| T4.1 + AC「注入触发条件可判定」+ AC「跨一致性」|
| 3 | **P0** · 准入连带面未写成 AC | ✅ **采纳**：升级为 AC，**逐件写死**期望状态（`cep_ssp_soc_minimal.json` 绿 ⇒ 断言 rc=0；`minimal_ssp_soc.template.json` 的 `"params": {}` 澄清为**生成器填充位** ⇒ **模板零变更** ⇒ 生成物已填 ⇒ 绿 ⇒ **仓内零连带红面**）| AC「准入连带面 · 逐件写死」+ Impact 行 |
| 4 | **P0** · 载体必须满足 `cep_e2e` sink 谓词（`e2e_metrics.hh:138`）否则 `judgeability` 永不产出 | ✅ **采纳**（载体改为 **3 模块**：`w` + `SspDrivenProtocolEngine` + `home`，照 `configs/cep_chi_rnf_e2e_b.json` 同型形态）| T4.4 + AC「载体满足 sink 谓词」|
| 5 | **P0** · `internal_errors_` 覆盖 `:235`/`:250`，但 ADR-CEP-24 AC-2 已证**不可达**且「⛔ 不得为其配族计数」⇒ 死指标反模式；反向 fixture ④ 不可构造 | ✅ **采纳**（**不设**该族计数）：改为**静态断言「分支存在 + 计数恒 0」**；反向 fixture 降为 3 条可构造 + 1 条静态断言 | T4.3 + What Changes 1 + AC「出口逐类可分」|
| 6 | **P1** · `judgeability` 写入与聚合口径未定 | ⚠️ **拆到 S2**（本 change 零冻结面 ⇒ ⛔ 不写 `judgeability`）；本 change 只交付**引擎侧 per-call 计数** | Out of Scope 首条 + Impact「`flow_undeclared` 的 run 级污染」|
| 7 | **P1** · 「判别力」AC 没写清改的是哪份 SSP、谁喂给引擎 | ✅ **采纳**：拆成**单元级**（两份 SSP 仅 `transition` 目标态不同 ⇒ `state_of` 必变）+ **端到端级**（写死 `cep.ssps` / `event_map_ref` 指向哪份 + scratch 目录形态 ⇒ 零写盘）| AC「判别力 · 单元级」+ AC「判别力 · 端到端级」 |
| 8 | **P1** · 「五步链闭合」是过程日志式不可判 AC | ✅ **采纳**（拆解）：本 change **零冻结面** ⇒ 五步链整条移到 **S2**；本 change 改用**可机判**的「零冻结面」AC（`git diff --name-only` ∩ `FROZEN_GLOBS` = ∅）| AC「零冻结面（本 change 的自证）」+ Impact 冻结面行 |
| 9 | **P1** · event map 不应塞进 `include/tlm/cep/ssp_event_maps.json`（该文件在通用层 ⇒ 破 `ADR-CEP-07A` 例外集口径；且把用户输入变成仓库权威）| ✅ **采纳**：落**新免授权目录 `configs/cep_event_maps/user/`** ⇒ `include/tlm/cep/ssp_event_maps.json` **零改动** ⇒ 例外集口径**不破**、铁律 2 **零改动**、用户输入**不进仓库权威面** | T4.2 + What Changes 5 + Impact 新增文件行 |
| 10 | **P1** · 8 任务 + 14 AC 打包一个 change 过重（冻结面五步链会拖住整体可验收性）| ✅ **采纳**：**拆 S1 / S2**（S1 = 本文件 · 零冻结面 · 机制侧最小闭环；S2 = 判定面 + 冻结面五步链 + spec + 文档）| 文首拆分说明 + Out of Scope 首条 |
| 11 | **P1** · 新建 guide 文档 + 5 处文档同步是包装膨胀 | ✅ **采纳**：**扩** `docs/guide/cep-ssp-e2e-demo.md` 一节（⛔ 不新建 guide）+ 保留必要的 `configs/AGENTS.md` / `scripts/README.md` / `docs/REPO-MAP.md` | T4.5 + What Changes 7 + Impact 修改文件行 |
| 12 | **P1** · 草稿 status 与正文不一致（「metis 1 轮已处置」但无 metis 结论段）| ✅ **采纳**（本文件含 metis 结论段；front matter 的状态行同步为「metis 1 轮已处置」）| front matter + 文末本段 |
| 13 | **P1** · `judged` 不得被读成「通过/一致」；禁词表有漏 | ✅ **采纳**（本 change 尚不写 `judged` ⇒ 表述纪律提前覆盖）：禁词表补「L3 已闭环」「L3 已达成」+「`judged` ≠ 通过/一致」条 | AC「表述纪律零禁词」+ Impact 表述纪律行 |
| 14 | **P2** · V-24-20（三条准入的第 3 条）无 AC | ✅ **采纳**：列为**人工评审项**（文档层 · 无独立机器闸）⇒ 登记在「已知残留 ④」+ AC 表述纪律行 | Impact「已知残留 ④」|
| 15 | **P2** · 路径参数边界（空串 / 相对 / 仓外 / 指向目录）无 AC、解析基准未定 | ✅ **采纳**：AC 两条（解析基准与 `load_instance_assembly_inputs` 一致 = 相对 CWD；边界 fail-closed 且**归因到参数面**而非协议码）| AC「路径解析基准写死」+ AC「路径边界 fail-closed」 |
| 16 | **P2** · 多引擎共享 `ssp_id` 的状态独立性 / `judgeability` 聚合口径无 AC | ✅ **采纳（部分）**：本 change 交付**状态按实例独立**的 AC；run 级 `judgeability` 聚合口径归 **S2** | AC「多引擎状态独立」+ Impact「`flow_undeclared` 的 run 级污染」|

> **不采纳 0 条**；**推迟到 S2 的 3 条**：#6（`judgeability` 写入与聚合）、#8 的五步链部分、#16 的聚合口径 —— 均属**冻结面**侧，S1 零冻结面 ⇒ S1 可独立验收。
