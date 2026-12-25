# CEP 使用手册(Stage 4+ 维护态交接)

> **本文件原为** [`docs/architecture/07-coherence-exploration-platform.md`](../architecture/07-coherence-exploration-platform.md) 的 **§12**(per 台账 Entry #333 架构文档治理 + 用户裁决 B:架构文档只放蓝图/方向/终态方案,实施状态与操作步骤迁出)。
> **子节编号保留 `12.x`** ⇒ 手册内 10 处 `§12.x` 自引用**零改写**;⛔ **不要**把子节重编号为 `1.x`。
> **定位**:Stage 4+ 维护态下的**操作手册**(只导航 + 操作步骤,⛔ 不复述 `07 号` 的 Status Update 内容、不产生状态判定)。
> **状态判定真源**:`objective-cep-platform §4.0`(队列位状态)+ `§4.0-a`(实例级状态)+ `§11 决策台账`(残余缺口)。

> **交付物定位**:本节是 `objective-cep-platform §8.3` ④「交接文档完成(CEP 使用手册 → `07 号` 扩充)」的**唯一交付物** —— Stage 4+ 维护态下的**操作手册**。
>
> **范围纪律(per 台账 Entry #332 ⑫ SF-5,逐字)**:本节**只做导航 + 操作步骤**,⛔ **不复述**`07 号` 其余 **N** 则 Status Update(以 `07 号` §末 索引 B 为准) 的内容(否则违反单源纪律 + 真源原则,且会无谓膨胀 M1 冻结件)。
>
> **本节不产生状态判定**:状态权威在 **`obj §4.0` / `obj §4.0-a`(原 `07 号` §11 已迁出)**(落地)/ `docs/adr/ADR-CEP-*`(决策)/ `objective-cep-platform §6.2`(DoD)/ **`07 号` §7**(实验契约);本节只给**读法与导航**。**本节只回答三件事:「去哪找 / 怎么操作 / 什么不能写」。**
>
> ✅ **本节说明已于 2026-11-14 更新**：`07 号` 已落 **`Status Update 2026-11-14(二)`**（口径 ④ 本体 + objective 归档）⇒ 原「本节不含台账 Entry #332 ⑪ 要求的『新 SU』」的**前提已消除**；⚠️ §12.7 与 §12.8 的**待重裁张力**已由 `07 号` 的 SU 2026-11-13 ② 的重裁**消除**（该两节的逐条标注保留，语义按重裁后的作用域读）。

## 12.1 10 分钟上手

| 步 | 动作 | 命令 / 入口 | 通过判据 |
|----|------|-------------|---------|
| 1 | 构建(OFF 路径) | `./build.sh` | 产出 `build/bin/cpptlm_tests` |
| 2 | 跑 CEP 测试 | `./build/bin/cpptlm_tests "[cep]"` | 全绿(用例数随版本增长 ⇒ **以当前输出为准**;2026-11-10 实测 **508 cases / 11516 assertions**,取数命令同上) |
| 3 | 跑 CEP 守门(**只读巡检**) | `for f in scripts/test/cep_*.sh; do case "$f" in *experiment_run.sh\|*h8_ab_runs.sh) continue;; esac; bash "$f"; done` | 逐个看 `rc`;⚠️ **三条例外**(cadence 闸会自然超期 / 跨仓缺失时跳过 / 部分闸会真跑实验并写盘)见 **§12.5** ⇒ ⛔ **`rc=0` 不等于「验证过」** |
| 4 | 看最小装配拓扑 | `configs/cep_chi_rnf_pe_minimal.json` | `cep.bridges[].protocol_instance` 指向**已声明**实例(`chi_rnf`) |
| 5 | 理解装配路径 | `src/core/module_factory.cc` | `instantiateAll` → **Step 0.25** 装配期判据(`run_channel_gate` / `run_ordering_gate`;FAIL ⇒ **模块创建前**即 `return false`)→ Step 7 注入 adapter → **Step 7.5** 桥成员互斥 `[BSS-01]`(命中 ⇒ **零桥挂载**)→ 桥挂载循环 |

**三条入口指针**(读不懂时按此顺序):

1. **这是什么** → `07 号` **§2**(6 层)/ **§3**(canonical 10 流)/ **§5.1.1**(协议族 → 实例 → adapter)
2. **为什么这么设计** → [`ADR-CEP-00`](../adr/ADR-CEP-00-platform-charter-and-governance.md)(治理宪章)+ `ADR-CEP-01` ~ `ADR-CEP-19`(各域决策)
3. **做到哪一步了** → **`obj §4.0` / `obj §4.0-a`(原 `07 号` §11 已迁出)**(活落地状态)+ `objective-cep-platform §4.0`(排队总表)

> ⚠️ **9 份 `configs/cep_*.json` = 7 份最小装配(`*_pe_minimal.json`)+ 2 份 E2E 双拓扑(`cep_chi_rnf_e2e_{a,b}.json`)**,⛔ **不含**通用 NoC router/link 形态(实测模块类型只有 `TrafficGenTLM` / `StubCacheEndpointTLM` / `CohIfResponderTLM` / `*ProtocolEngine`)⇒ **第 6 层(传输)在 CEP 侧无运行时实现**,详见 **§12.2**。

## 12.2 载体地图

> **本表回答「去哪找」**;⛔ **状态判定不在本表**(状态真源 = **`obj §4.0` / `obj §4.0-a`(原 `07 号` §11 已迁出)**)⇒ 表内括注仅作**读法提示**,**不是状态源**。逐文件职责见各文件头注释。

| 层(`07 号` §2) | 代码载体 | 声明源 / 配置 | 判据载体 |
|---------|---------|--------------|---------|
| **1 Stub Cache** | `include/tlm_legacy/cep/stub_cache_core.hh`(纯类,5 态 + 4 值 `Perm`)+ `stub_cache_endpoint.hh`(端口面 wrapper) | — | `test/test_cep_stub_cache_core.cc` · `test_cep_stub_cache_e2e.cc` |
| **2 Coherence Interface** | `include/bundles/cep_coherence_bundles_tlm.hh`(`CohIfBundle`:**只覆盖 10 流中的 5 条 RN 侧流**) | `include/tlm_legacy/cep/fabric.json`(2 网络 × 4 VC) | `test/test_cep_canonical_flow_contract.cc`(13 条载体) |
| **3 Protocol Engine** | `include/tlm_legacy/cep/protocol_engine_base.hh`(`ProtocolEngineBase<N>`,**ChStream 端口面**) + 6 个 `*_protocol_engine.hh` | `include/tlm_legacy/cep/protocol_instances.json`(**实例声明源**;⚠️ 实例数以该文件为准 —— `obj §4.0` / `obj §4.0-a`(原 `07 号` §11 已迁出) 的计数行可能滞后) | `test/test_cep_engine_and_numbering_contract.cc` |
| **4 Directory & Ordering** | `sharer_tracker.hh` / `address_resolver.hh` / `ordering_point_checker.hh` / `cxl_dcoh_tracker.hh` / `tilelink_tree_manager.hh` / `broadcast_null_tracker.hh` | `protocol_instances.json` 的 `sharer_tracker` + `sharer_tracker_rationales` | `test/test_cep_sharer_tracker_base.cc` · `test_cep_ordering_point_checker.cc` |
| **5 Fabric Collective Plane** | `collective_plane.hh`(`CollectivePlaneIf` 7 方法 + `Null` / `Local`)+ `fabric_collective_plane.hh`(**唯一数据路径真实现**) | `include/tlm_legacy/cep/collective_planes.json`(4 binding) | `test/test_cep_collective_plane_base.cc` · `_contract.cc` |
| **6 Fabric & Transport** | ⛔ **CEP 侧无自有运行时传输实现**(`include/tlm_legacy/cep/` 下无 router / credit 模型);⚠️ **VC 分配是声明式**(`vc_binding` + `fabric.json` 的 `vc_count`)⇒ **无运行时 VC 分配器**。✅ **但 coherence 流量已可穿过通用 `RouterTLM` 构成的 XY mesh**:互联件可收进 `CepMeshInterconnect` 容器(`include/tlm_legacy/cep/cep_mesh_interconnect.hh`),拓扑见 `configs/cep_mesh_e2e.json` + `configs/interconnect/cep_mesh_2x2.json` | `fabric.json` + `collective_planes.json` 的 `collective_vc_reservation`(当前 **空**) | `channel_dependency_graph.hh` 的装配期无环检查(死锁自由性) · `test/test_cep_mesh_e2e.cc`(mesh 级端到端) |
| **跨层 · 装配** | `include/tlm_legacy/cep/instance_assembly_gate.hh`(`[IAG-01]`~`[IAG-07]`)+ `bridge_module_membership.hh`(唯一实现,禁双实现) | JSON 的 `cep.bridges` | `test/test_cep_instance_assembly.cc` · `test_cep_bridge_reattach_guard.cc` |
| **跨层 · 桥** | `include/framework/protocol_bridge.hh`(`ProtocolBridgeEr` / `ProtocolBridge<InB,OutB,Ordered>`)+ `include/tlm_legacy/cep/cohif_noc_bridge.hh` | JSON 的 `cep.bridges[]` | `test/test_cep_protocol_bridge_contracts.cc` |
| **跨层 · 规约** | 6 个 `*_state_spec.hh`(表驱动 `transition`;**无 `chi_rnf_state_spec`** —— CHI 状态内联在 adapter) | — | `test/test_cep_*_state_spec.cc`(6 份) |

**8 adapter / 6 engine 的分工**:`adapter` = 状态**规约**的消费者(转移表 + `perm` 投影);`engine` = 运行时插件(`ChStreamModuleBase` 派生)。⚠️ **两者强度不等**,且**强度分级随实现演进** ⇒ ⛔ **本节不给分级清单**(会腐化)⇒ **分级读法见 `obj §4.0` / `obj §4.0-a`(原 `07 号` §11 已迁出) 与`07 号` 的分级读法(该段已迁出 → Entry #246)**;⛔ **不得**由「有引擎文件」推出「协议语义已实现」。

### 12.2.1 「引擎」三词定义 + B3b 分母读法

> **本小节是「词义定义」,⛔ **不是强度分级表** —— 上方「⛔ 本节不给分级清单(会腐化)」的禁令**继续有效**:本小节只定义**三个词各指什么**,⛔ **不给「谁更强」的排序**。
> **设立缘由(2026-11-20 · architect 追认裁决)**:仓内对「引擎」曾并存 **5** 与 **6** 两个计数(`07 号` §2.1 分层图注 / `cep/protocol-engine.md` §5.1 注 = **5**;本节上方「8 adapter / 6 engine」= **6**)⇒ 两者数的**不是同一物**,但**都没定义「引擎」** ⇒ 读者无从判断哪个对。裁决记录 = `.rddf/reviews/cep-gap-plan-adjudication-q1-q11-2026-11-20.md` §2.1。

| 词 | 定义 | 取值域(2026-11-20 实测) |
|----|------|------------------------|
| **adapter** | 状态**规约**的消费者(转移表 + `perm` 投影),**无运行期** | **8** —— `include/tlm_legacy/cep/` 的 8 个协议 adapter(⛔ **不含** `adapter_contracts_loader.hh` / `adapter_schema_contracts.hh` 两个加载器) |
| **engine 文件** | `include/tlm_legacy/cep/*_protocol_engine.hh` 的**文件计数**(⛔ **含** Null 外壳) | **6** —— `chi_rnf` · `cohif` · `mesif` · `moesi_gpu` · `tilelink` · `ualink` |
| **协议族引擎** | engine 文件中**承载该协议族状态机**者(⛔ **排除** Null 外壳) | **5** —— `chi_rnf` · `mesif` · `moesi_gpu` · `tilelink` · `ualink` |

**Null 外壳的定性**:`include/tlm_legacy/cep/cohif_protocol_engine.hh` 的 `CohIfNullProtocolEngine` 是 **Null 可注册外壳**,**零新语义** ⇒ 它是 **engine 文件**,⛔ **不是协议族引擎**;其在本仓的正当用途是**反向 fixture 的对照基线**(⛔ **不得**计入任何「协议语义已实现」的宣称)。

**B3b 分母读法(分面口径为唯一真源)**:

- **分面口径(真源)** = `B3b-1`(**规范可读族**)与 `B3b-2`(**受限族**)**两条独立可判的判定面**(拆分依据 = 用户裁决 Entry #251 的「选项戊」;见 §12.7 的两行表)⇒ ⛔ **两条各自独立可判**,⛔ **不得**把一条的 ✅ 扩写到另一条。
- **合并写法(派生)** = 「`2/6`」⇒ **6 = 2 + 4**(已达成族数 / 全族数)⇒ 它**恒等于** `B3b-1` 达成数 + `B3b-2` 达成数。
- ⛔ **裸「2/6」不得单独出现** —— 每次出现**必须带分面分解**(`2/6 = B3b-1 2/2 + B3b-2 0/4`)⇒ 否则读者会把 `2/4` 与 `2/6` 混读。
- ⛔ **分母永不可缩**:`B3b-2` 的 4 族与 `B2` 的 66 条**同样不可缩**(⛔ 授权 ⭕ 不等于分母可减)。

## 12.3 新增协议族的标准流程(add-feature + 单 change)

> **适用范围**:Stage 4+ 维护态(**不再串行排队**,per `objective-cep-platform §4.5`「维护模式:新协议接入走 add-feature + 单 change」)。

| 步 | 动作 | 落点 / 载体 | 硬约束 |
|----|------|------------|-------|
| 0 | **先判「转移表真源」是否成立** | 判定式 T1–T4 = [`cep/protocol-engine.md`](../architecture/cep/protocol-engine.md) §5.1.5;**逐族当前判定 = 台账 `Entry #249` ① 的 `D-3` + `objective-cep-platform §6.2` 的 B3b-1 / B3b-2**（原文出处 = `07 号` 的 `Status Update(2026-11-06)` §②/§③，per Entry #339 已收敛为归宿指针） | ⛔ **T1–T4 未全满足 ⇒ 不补引擎**(补 = 推理填空,per 台账 Entry #238) |
| 1 | 建 feature fragment(**条件步**) | `rddf roadmap add-feature cep --phase-refs phase-10,phase-11` | **触发条件** = 「phase-11 注册 **且** ≥2 CEP changes 跨 phase-10/11 分布」(`.rddf/roadmap.md` Features 段);⚠️ **今日 phase-11 未注册 ⇒ 本步暂不执行**;⛔ 单 phase 退化形态(零信息量)不建 |
| 2 | 建**单** change(两段式) | 规约层 + 实现层(先例:队列 #10 ~ #14) | **KPI Proposed 并发 ≤ 1**(`objective-cep-platform §5.4`) |
| 3 | 落**状态规约载体** | `<family>_state_spec.hh`(置于 `include/tlm_legacy/cep/`,表驱动 `transition` + 逐格 `basis`) | ⛔ **零自有表副本**(adapter 委托规约载体);⚠️ **例外**:若族的状态机**内联在 adapter**(CHI RN-F 先例,per 同段 §③)⇒ **不**新建载体,改走 adapter 内联表 + 对应契约面 |
| 4 | 落 **adapter** | `<family>_adapter.hh`(置于 `include/tlm_legacy/cep/`) | 转移 API 与 `is_silent_upgrade` 的语义边界 |
| 5 | 落 **engine** | `<family>_protocol_engine.hh`(置于 `include/tlm_legacy/cep/`) | 继承 `ProtocolEngineBase<N>` + `set_stream_adapter()` |
| 6 | 登记**实例声明**(13 键) | `include/tlm_legacy/cep/protocol_instances.json`(schema = `protocol_instance.schema.json`) | `id` / `family` / `adapter` / `status` / `protocol_version` / `flow_support` / `perm` / `atomic` / `consistency_labels` / `ordering_assumption` / `vc_binding` / `sharer_tracker` / `combination_capabilities` |
| 7 | 登记**静默升级**(若有) | `include/tlm_legacy/cep/perm_upgrades.json` | `UNIQUE → WRITEBACK` 形态;⛔ 4 值 `perm` 表达不了的升级**必须**在此登记 |
| 8 | 落**判据 + 反向 fixture** | `test/test_cep_<family>_*.cc` + `cep_<family>_reverse_verify.sh`(置于 `scripts/test/`) | ⛔ **只测不拦不算载体**(须「破坏输入必红」) |
| 9 | 装配期校验 | `instance_assembly_gate.hh` + `adapter_schema_contracts.hh` | 声明 ↔ schema **双向**映射(闸 `cep_decl_alignment_check.sh` + `cep_decl_reverse_verify.sh`) |
| 10 | 冻结面五步授权 | 见 **§12.6** | ⛔ **台账与清单不得合并提交** |

> ⚠️ **先例指针**:队列 #6(`moesi_gpu`)· #8(`chi_rnf`)· #9(`mesif`)· #10(`cxl_2_0`)· #11(`tilelink_c`)· #12(`cxl_3_0_symmetric`)· #13(`nvlink_4`)· #14(`ualink_4`)—— 逐队列的交付面与偏离登记见 `objective-cep-platform §4.0`。

## 12.4 实验 4 件套跑法

**产物形态**(per **`07 号` §7.1** 契约):每个 run 一个目录(目录名 = `run_id`,格式 `{protocol}-{topology}-{directory}-{timestamp}`),置于 `experimental/`,下含 `simulation_config.json` + `trace.h5` + `metrics.json` + `report.html`。

> ⚠️ **仓内实际布局与契约有三处差异**:① 实际目录**多一层**(`experimental/run-<ts>-<tag>/<hN>/`)⇒ 4 件套在**子目录**里;② 目录命名**不含 `07 号` §7.1 的 `{protocol}-{topology}-{directory}` 段**(实测 `run-2026-11-09-cep-e2e` / `run-<ts>-<tag>`,per SU · 十五 D-9 已登记「无拓扑后缀」);③ stub-cache E2E 类 run **只入库 2 件**(`metrics.json` + `simulation_config.json`,per SU · 十五 D-9)⇒ ⛔ **不是** 4 件套齐全 ⇒ 该类 run **不得**作 B4 证据(见本节「三条硬约束」②)。

| 步 | 命令 | 闸 |
|----|------|-----|
| 1 | 跑实验 | `bash scripts/test/cep_experiment_run.sh` |
| 2 | A/B 对比 | `bash scripts/test/cep_h8_ab_runs.sh` |
| 3 | 观测键齐备性 | `bash scripts/test/cep_b4_observation_keys_check.sh` |
| 4 | IC3 三态 fixture | `bash scripts/test/cep_ic3_report_states_check.sh` |
| 5 | 预登记漂移 | `bash scripts/test/cep_prereg_drift_check.sh` |
| 6 | 台账 ↔ 仓内 run 对账 | `bash scripts/test/cep_e2e_reconcile_check.sh` |
| 7 | 渲染报表 | `python3 tools/render_report.py <exp_dir>`(`exp_dir` 是**必填位置参数**;其余工具见 **`07 号` §7.3**) |

**三条硬约束**(⛔ 违反即达成无效):

1. **兜底契约**:不可观测 metric 标 `not-collected` + per-metric `_not_collected_reason`;⛔ **禁止**省略 / 写 `0` / 写 `-1`(per **`07 号` §7.2**)
2. **达成不得仅依赖 run-validity**:违例类(`deadlock_violations` / `memory_violations`)若为 `not-collected` ⇒ IC3 判「**⚪ 不适用**」且该 run **不得**作任何一致性安全断言的证据(per `objective-cep-platform §6.2` B4)
3. **验证深度须声明**:每个实验须声明 `verification_mode` ∈ {`exhaustive`, `bounded_random`, `sampled`} + `verification_scope`;`bounded_random` / `sampled` 的结果 **不得**表述为「已证明无死锁」(per **`07 号` §7.2.1**)

> ⚠️ **已知软点**:`cep_b4_observation_keys_check.sh` 会**自行用 h5py 从 `metrics` 反向合成 `trace.h5`** ⇒ 对「`trace.h5` 由仿真器真实写出」这一环节**无判别力**(只覆盖 metrics 侧观测键)。已登记为独立 backlog。

## 12.5 闸清单

**44 个可执行 `scripts/test/cep_*.sh`**（另有 1 个被 `source` 的共享 helper `cep_test_shadow.sh` ⇒ 磁盘共 **45 个 `cep_*.sh` 文件**）,按职责 7 类:

| 类 | 数量 | 代表 |
|----|:----:|------|
| 冻结面校验 | 1(其反向脚本**已计入**下方 19) | `cep_freeze_check.sh` · `cep_freeze_reverse_verify.sh` |
| 文档同步 / ADR 结构 | 3 | `cep_docs_sync_check.sh` · `cep_doc_ref_check.sh` · `cep_adr_structural_check.sh` |
| 漂移 / 声明对齐 | 10 | `cep_decl_alignment_check.sh` · `cep_archforge_alignment_check.sh` · `cep_prereg_drift_check.sh` · `cep_e2e_reconcile_check.sh` · `cep_index_position_check.sh` · `cep_validate_topology_reconcile_check.sh` · `cep_iag_gate_reconcile_check.sh` · `cep_decision_block_check.sh` · `cep_spec_strict_check.sh` · `cep_dod_reading_check.sh` |
| 实验运行器 | 4 | `cep_experiment_run.sh` · `cep_h8_ab_runs.sh` · `cep_b4_observation_keys_check.sh` · `cep_full_green_run_check.sh` |
| 登记 / 状态核查 | 6 | `cep_b3b2_deferral_check.sh` · `cep_b3b2_d4_probe_check.sh` · `cep_b3b2_d4_quarterly_review.sh` · `cep_b3b2_archive_form_check.sh` · `cep_ic3_report_states_check.sh` · `cep_b4_coupling_probe.sh` |
| **变异证据(reverse verify / fail-closed)** | **19** | 17 个 `*_reverse_verify.sh` + `cep_source_effect_check.sh` + `cep_tilelink_engine_failclosed.sh` |
| 闸自检 | 1 | `cep_gate_selftest.sh`(对**闸自身**跑回归 fixture) |

> ⚠️ **本表「代表」列是人工策展**(分类属语义判断)⇒ ⛔ **不机器派生**;但**「数量」列须与磁盘实测一致**(2026-11-19 实测:44 = 1+3+10+4+6+19+1)。

**读闸纪律**:

- ⛔ **「跳过」与「跑过」必须可区分** —— 退出码都是 `0` ⇒ **不可**把跳过读成通过。⚠️ **token 不统一**:`cep_decl_alignment_check.sh` 打印 `[SKIP]` / `[RUN]`,而 `cep_archforge_alignment_check.sh` 只打印「· 跳过:」(**无 `[SKIP]` token**)⇒ **以闸的实际输出为准**
- ⛔ **cadence 闸会自然超期**:`cep_b3b2_d4_quarterly_review.sh` 内含「≤100 天未执行即红」断言(最近真实执行 2026-11-09)⇒ **该闸转红与代码无关**(该脚本**刻意不注册 ctest**,以免无关 PR 批量变红)⇒ ⛔ 不作回归信号
- ⛔ **部分闸会真跑实验并写盘**:`cep_experiment_run.sh` / `cep_h8_ab_runs.sh` ⇒ **只读巡检请排除这两个**
- ⛔ **无退出码语义的 `echo PASS` 不算闸** —— 每个闸的 PASS 必须带计数
- ✅ **近半数闸自带反向 fixture**(19 / 44)⇒ 「破坏输入必红」是默认强度要求,⛔ **新增闸须附决定性变异**

> ⚠️ **名单的权威来源 = `ls scripts/test/cep_*.sh`**(45 个文件 = **44 个可执行闸** + 1 个被 `source` 的共享 helper `cep_test_shadow.sh`)⇒ ⛔ **不得**以文档里的数字为准。**登记处现状(2026-11-19 实测)**:`scripts/README.md` §CEP 契约守门脚本 **44 行**(= 44 个可执行闸;共享 helper 单列)· `AGENTS.md` **各处以「数量以 `ls scripts/test/cep_*.sh` 为准」表述**(⛔ 不固化数字)· `docs/ONBOARDING.md §5.5` **只列部分**(导航性质,⛔ 不作计数源)。
>
> ⚠️ **另有 10 个 CEP `.py`**(`cep_adr_structural_check.py` / `cep_b3b2_d4_probe_validate.py` / `cep_b4_observation_keys_check.py` / `cep_decision_block_check.py` / `cep_dod_reading_check.py` / `cep_gate_harness.py` **6 个被 `.sh` 闸调用** + `cep_invariant_map_check.py` / `cep_spec_purpose_batch1_check.py` / `cep_spec_purpose_batch3_check.py` / `cep_spec_purpose_batch3_gen.py` **4 个独立**)⇒ ⛔ **不单独计入 44**。

## 12.6 冻结面五步授权链

**M1 冻结集**:产物数 = 清单的 `artifact_count`(⛔ 本行**不固化数字** —— 冻结面随入集演进,数字会静默腐化;实时取值:`python3 -c "import json;print(json.load(open('docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json'))['artifact_count'])"`)。清单载体 = `docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json`(逐条 sha256 与 `globs` 展开的文件**完全重合** + `exclusions` **0** 条;重合性即 `artifact_count == len(artifacts)`)。

> **范围口径(per 台账 Entry #324 C-2′)**:冻结面 = **glob 全量 + 显式排除表(当前为空)** ⇒ **新文件自动入集** ⇒ ⛔ **不需要**逐条登记「未冻结」(原枚举式登记表 `test/cep_freeze_scope_registry.json` **已于 2026-11-10 退役**)。

**改冻结件的五步授权链**(⛔ **不得合并提交**):

```
1. 台账 Entry 先落(授权记录)          ← planner 写 .rddf/roadmap/objectives/obj-cep-platform.md §11
2. 产物 commit                        ← builder
3. bash scripts/test/cep_freeze_check.sh --update --authorized-by "Entry #N"
4. 清单单独 commit                    ← builder
5. 无参复验(bash scripts/test/cep_freeze_check.sh)rc=0 且 provenance 一致
```

**四条硬约束**:

- ⛔ **缺 `--authorized-by` ⇒ 拒绝写盘**(闸会校验台账 `§11` 真实存在该 id 的 Entry)
- ⛔ `--update` 必须在**产物 commit 之后**跑 ⇒ 否则 provenance 不成立(清单描述的不是该 commit 的内容)⇒ 闸 **rc=1 阻断**
- ⚠️ **清单 commit 之后**,`frozen_at_commit` 落后 HEAD 一个 commit 是**常态且不阻断**(闸仅告警)⇒ ⛔ **不要为消除该告警重复 `--update`**
- ⛔ **台账与清单不得合并提交** —— 合并会使 `frozen_at_commit` 指向错误 commit

**先例**:台账 Entry #319 → 产物 commit `25f7aade` → `--update`(清单 diff **恰 4 处**)→ 清单 commit `6f01a8cd` → 无参复验 rc=0。

## 12.7 DoD 读法(B3b-1 vs B3b-2 + ⏭ 登记语义 + 禁写 `✅(⏭)`)

**终局 DoD 12 条**真源 = `objective-cep-platform §6.2`。本节只给**读法**,⛔ 不复制条款。⚠️ **禁令的权威文本 = 台账 `objective-cep-platform §6.2`(B3a / B3b 拆两行 + **防自伪条款**)**—— 原文在 `07 号` 的 `Status Update 2026-11-04` ① 段,per 台账 Entry #339 收口已**收敛为归宿指针**;本节只给读法,⛔ 不另立禁令。

**两条必须分开读的 DoD 行**(per 台账 `objective-cep-platform §6.2` 的「一词两义」拆两行裁决 —— 原文出处 `07 号` 的 `Status Update 2026-11-04` ① 段):

| 行 | 含义 | 当前值 | 读法 |
|----|------|:-----:|------|
| **B3b-1** | 运行时 ProtocolEngine(**规范可读族**) | ✅ **2/2** | CHI RN-F + TileLink-C —— 仅指「规范可读且四要件全满足的 2 族」 |
| **B3b-2** | 运行时 ProtocolEngine(**受限族**) | ⏭ **0/4** | CXL 2.0 非对称 / CXL 3.0 对称 DCOH / NVLink / UALink |

**⛔ 四条禁写**:

1. ⛔ **不得**把 B3b-1 的 ✅ 扩写为「B3b 整体达成」
2. ⛔ **不得**写 `B3b-2 ✅(⏭)` 形态(⛔ **单一状态 token**;N = 0 时一律 `⏭`,**永不 ✅**)
3. ⛔ **不得**把 B3b-2 整行改写为「已达成」—— 「DoD 降格后仍宣称达成」是明确禁止的失败模式。📌 **本条作用域已重裁**(per 台账 Entry #373):作用域与例外**见 `07 号` 的 `Status Update 2026-11-13` ②**(⛔ 本行不复制作用域定义)。⚠️ 现行登记口径仍 = 口径 ②(挂起);口径 ④ **未 ratify**。⛔ **不回改 `07 号` 的 `Status Update 2026-11-04` ① 段原文**(per 台账 Entry #264 / Entry #284 的先例形态)
   📌 **2026-11-14 更新（per 台账 Entry #419）**：口径 ④ **已于 2026-11-14 经用户 ratify 生效** ⇒ 上句末尾「口径 ④ **未 ratify**」为**该行撰写时的历史状态**；⛔ **本行（锚行）字面按 `cep_dod_reading_check.py` 的 S2「整行唯一」判据逐字保留**，现行事实以本续行为准。⚠️ objective 同日归档（终局 Ⅲ-甲）⇒ 但 `B3b-2` = **0/4 ⏭** 未变、终态 DoD Go **仍挂起**。
4. ⛔ **不得**用「**永久冻结**」措辞 —— 4 族的阻塞是「**外部条件 + 人力资源受限**」(逐族触发条件见 `test/cep_b3b2_deferrals.json`)

**📌 2026-11-20 追认裁决新增的两条读法**(architect · 裁决记录 = `.rddf/reviews/cep-gap-plan-adjudication-q1-q11-2026-11-20.md` §2.2 / §2.3):

5. ⛔ **不得**由「`objective-cep-platform §0` 的 DoD **12 项全 ✅**」推出「**平台已完成**」—— DoD 12 项的真源在 `§0`,而**终态 DoD Go 的真源在 `§6.2`**(`B3b-2` = **`0/4 ⭔`** ⇒ **终态 Go 仍挂起**,per 台账 Entry #264)⇒ ⚠️ **B3b 不在 `§0` 的 12 项列表内**(只在 `§6.2`)⇒ 「12/12 ⇒ 完成」这条读法路径**无拦截点**,本条即为该拦截点。📌 **不要**把本条读成「DoD 12 项的 ✅ 有问题」—— 12 项**逐项有证据支撑**(⛔ 不存在假宣称);本条只拦**跨节的完成推论**。
6. ⛔ **不得**把 `objective-cep-platform §6.2` 的 **B2 行标题措辞**「66 条守门 invariant 逐条有牙载体 100% 覆盖」读作「**契约失真 / 需重开 DoD 7 口径改判**」—— 该措辞是台账 **Entry #232**(2026-11-05 [scope-change])**显式授权的「改判」**(⛔ 不是澄清);其「**N 项有牙载体 + M 项授权 ⭕**」登记形态就在**同节下一行**,且与机器判据 `scripts/test/cep_invariant_map_check.py` 判据 ③(「有牙载体 ∪ 授权 ⭕ == 66 集合」)**自洽** ⇒ ⇒ **⛔ 不得**据该标题重开改判;若将来确需再改 ⇒ **须 user re-ratify**(per 台账 Entry #419 已 ratify 的口径 ④ + `objective` 的改判纪律)⇒ **⛔ 不由 planner 原地改写**(台账 append-only)。

**⭕ 登记形态**(B2 同型;分母恒定,⛔ **永不可缩**):

```
B2 ✅ 66/66(N 项有牙载体 + M 项授权⏭,映射表全绿,Entry #XXX)
```

- **分母 = 66**(编号位 67)· **N ≥ 1**(全 ⏭ ⇒ **不得**登记为达成)· **M = 66 − N** 为授权 ⏭ 项,须**逐条机器可查登记**
- **当前实测**:**66 项有牙载体 + 0 项授权 ⏭** ⇒ `test/cep_invariant_assertion_map.json`(**66** 条,派生视图)+ `test/cep_invariant_deferrals.json`(**0** 条 · `deferrals` = `[]`)。⛔ 「61 + 5」是 **2026-11-06 达成时点**的 N/M 分解快照(per 台账 `objective-cep-platform §6.2` 的「当前分母口径」条 · 台账 **Entry #535** · **G-20** 订正)⇒ **不得再作当前口径**;⚠️ **分母 66 恒定未变**(编号位 67)⇒ 本次只变分解,⛔ 不动分母
- ⛔ **映射表是生成物**(`// INV-CARRIER: <id>` 刚性标记)⇒ **不是**手写口径源;**重新生成** = `python3 scripts/test/cep_invariant_map_check.py --generate`

**终态 Go 的当前状态**：**⏳ 挂起**（口径 ②，per 台账 Entry #264；⚠️ **objective 已于 2026-11-14 归档(终局 Ⅲ-甲,⏸ 暂存语义)** —— 但「objective 归档」≠「DoD Go 已开」≠「`B3b-2` 已关闭」⇒ 终态 Go **仍挂起**）。口径 ④「条件化终局 + `B3b-2` 判定规则预登记」**已于 2026-11-14 经用户 ratify 生效**（MUST-FIX-1~4 全部落地）⇒ 但 `B3b-2` = **0/4 ⏭** ⇒ **终局 Ⅰ 不触发** ⇒ 终态门**仍不开**；⚠️ 生效的只是「**N ≥ 1 之日的登记格式**」⇒ 将来任一受限族解冻后按 `✅ N/4`（N ≥ 1 + M 授权⏭ 逐族机器可查）登记。本体 SU 已落 `07 号` 的 `Status Update 2026-11-14(二)`。

## 12.8 未结义务清单

> **本清单只列「机器可查载体已存在」的未结项**;其余未结讨论散落在台账 §11 与各 SU,⛔ **不在此复述**。
>
> ⚠️ **状态判定不在本表** —— 各行的「当前是否仍成立」以**载体文件与台账**为准(本表是**导航**,不是状态源)⇒ 各项闭合后本表即过期 ⇒ ⛔ **不得**把本表读作「实时状态」。
> ⚠️ **定位精化**(2026-11-12,per 台账 **Entry #377** 的 T9)——本表 = **导航 + 历史登记**;表内的删除线行 = **历史闭合标记**(per 台账 Entry #342),⛔ **同样不是状态源**。
> ⇒ **唯一状态源** = OpenSpec change 的 `tasks.md` 勾选 + `proposal.md` 状态行(per `obj-cep-platform §4.7` 硬规则 1);⛔ 本表**不引入状态列**(加状态列 = 造出第二状态源)。

| 类别 | 项 | 载体(机器可查) | 阻塞类型 | 解除触发 |
|------|-----|---------------|---------|---------|
| **受限族**(B3b-2 = 0/4) | CXL 2.0 非对称 | `test/cep_b3b2_deferrals.json` | **external** | ECA 解除 / 联盟发布可读规范 / 人类成员条款摘要 |
| | CXL 3.0 对称 DCOH | 同上 | **external** | 同上 |
| | NVLink | 同上 | **external** | NVIDIA 发布**条款级**规范(白皮书 / 编程指南**不算**) |
| | UALink | 同上 | **external** | Evaluation Copy 约束解除 / 联盟发布公开规范 |
| ~~**invariant ⏭**(5 条)~~ | ✅ **已闭合**(2026-11-20 **I-5** 清 3 条 + 2026-11-21 **I-6** 清 2 条 ⇒ 真建模落地)—— `CEN-Ib8` / `INV-CEP-08-IC1` / `INV-CEP-09-IC2` / `INV-CEP-13-IC1` / `INV-CEP-13-IC3` | `test/cep_invariant_deferrals.json`(`deferrals` = `[]`)+ 映射表 `test/cep_invariant_assertion_map.json`(66 条) | — | — (per 台账 **Entry #535** · **G-20** 订正) |
| **ADR 归因**(19 条) | `condition_unmet` 2 · `carrier_buildable_id_blocked` 10 · `carrier_present_id_absent` 2 · `doc_layer_manual_review` 5 | `test/cep_adr_structural_deferrals.json` | 见逐条 `disposition` | **建 id 架构性不可行** ⇒ 归类收敛(per Entry #326/#331);⛔ 不新建 id |
| **口径 ④ 实施轮** | MUST-FIX-1 / MUST-FIX-2 | 台账 Entry #332 ⑧ | ✅ **已完成**(2026-11-12,change `cpptlm-cep-dod-reading-consistency` 已归档;MUST-FIX-3/4 已于 2026-11-12 / 13 落地(Entry #385 / #386)；口径 ④ 已于 2026-11-14 经用户 ratify 生效 —— 回执 per 台账 **Entry #375** 归档回执 + **Entry #376** 验收 15/15 AC PASS) | —(已闭合) |新 SU 落地时)执行;⚠️ **重裁落地前 §12.7 禁写 #3 按绝对禁令执行** |
| | MUST-FIX-3 / MUST-FIX-4 | 台账 Entry #332 ⑧ | ✅ **已完成**（2026-11-12 / 13，`## §14` 归档态段 + 回滚路径；回执 per Entry #386） | 已闭合（2026-11-12 / 13） |
| ~~**闸强度缺口**~~ | ✅ **已闭合 2026-11-12**(per 台账 Entry #342)—— `cep_b3b2_deferral_check.sh` 的恒真 grep 段(grep `$DECL` **自身**)已删,改为**集合覆盖 + 逐族锚校验**;⛔ 本表状态判定以**载体文件与台账**为准 | 同脚本 | ✅ 已闭合 | 决定性变异:删 1 族 / 同族加第 2 条 ⇒ 必红 |
| ~~**守门软点**~~ | ✅ **已闭合 2026-11-12**(per 台账 Entry #342)—— `cep_b4_observation_keys_check.sh` 的自合成 `trace.h5` 已加 `[synthetic-fixture]` **显式标注**且 exit 0 ⇒ 强度可被 grep 观测,⛔ 不欺 | 同脚本 + 本节 **§12.4** 尾注 | ✅ 已闭合 | 闸头注释写明「本闸 = 文件级」 |
| ~~**登记处不完整**~~ | ✅ **已闭合 2026-11-12**(per 台账 Entry #342)—— `cep_index_position_check.sh` / `cep_e2e_reconcile_check.sh` 已登记进 `scripts/README.md` 守门表;`AGENTS.md` 的闸数已改为「以 `ls scripts/test/cep_*.sh` 为准」;索引位置闸已强化为**三合一**(实际 `## ` 数 == 自述 == 表行数 + 行号逐行 + 标题覆盖) | 三处登记文档 + `scripts/test/cep_index_position_check.sh` | backlog | 独立 change 补齐登记 + 给索引闸加「标题计数 == 行数」断言 |
| ~~**工具 backlog**~~ | ✅ **已闭合 2026-11-12**(per 台账 Entry #342)—— 索引生成器已落仓 `scripts/cep/generate_doc_index.py`(连跑 2 次逐字相同 ⇒ 幂等);索引 A 28 行 + 索引 B 15 行全量 + 行号实测 | `07 号` §末 文档索引 | ✅ 已闭合 | 对账闸 `cep_index_position_check.sh`(ctest 注册) |
| **范围外既有状态** | 非 CEP 线归档件 delta 无对应 main spec | `openspec/changes/archive/` | — | ⛔ **不属 CEP 线** ⇒ 不影响 `§8.3` ①;**明细见台账 Entry #332 ⑫ SF-4**(⛔ 计数随归档增长 ⇒ 本节不复述数字) |

> ⚠️ **本清单不含**下列两项 —— 二者的**状态判据不在本清单**,处置见各自出处:
> - **「全绿 run」缺口**(SU · 十五 ①)—— ✅ **拓扑级已闭合(2026-11-13)**:`experimental/run-20261113-151310-cep-full-green/`(`run_id = cep-full-green-2026-11-13`,`hypothesis_id = h3`)的 `ic3_verdict = ✓ 通过`(两违例类**均实测**为 0)· 载体 = 台账 **Entry #396**(7 字段)+ `test/cep_e2e_runs.jsonl` 第 3 条;⚠️ **口径(⛔ 随引用重复)**:本装置**无 sharer 语义** ⇒ SWMR 结构上不可达;写数据**恒 0** ⇒ 无版本语义 ⇒ data-value 无判别力 ⇒ 该 0 是「**本装置无该形态**」的 0(⛔ 不得称「检测力已证」);⚠️ **非**「所有协议族 / 所有拓扑达成」;
> - **装配闸未挂 `validate_topology` CLI 的不对称**(SU · 十七 ② 末条)—— ✅ **已闭合 2026-11-13**(per 台账 **Entry #381** 归档 + **Entry #387** 验收):IAG 族**两臂同补** —— ① 装配路径臂(`src/core/module_factory.cc` **Step 0.26**,FAIL ⇒ 装配失败且**零副作用**)② 离线 CLI 臂(`examples/cep_instance_assembly_gate.cc` + `validate_topology` 的**单列第二段**,9 份 CEP config)⇒ 两臂**共用同一份**判据实现与加载规则 ⇒ `instantiateAll` 与 CLI 对同一 config 的结论**必然一致**。
>   ⚠️ **口径订正(2026-11-13,per 台账 Entry #379 ②)**:原登记(Entry #358)称「CLI 未挂 IAG 闸族 ⇒ 两侧结论**可能不一致**」—— **实测偏窄**:IAG 族在 `instantiateAll` 侧**原本也没有**执行臂(`module_factory.cc` 全文 0 命中 `run_instance_assembly_gate`)⇒ 实为「**两侧一致地都不挂**」⇒ 缺陷面更宽 ⇒ 修法必须**两臂同补**(已按此实施)。
> - **证据档位阶梯**(`ADR-CEP-20` 决策 6)—— 本清单**不含**三档阶梯与档位声明义务(它们是**读法约束**,不是未结项)⇒ 见本手册 **§12.9** + `docs/adr/ADR-CEP-20-topology-ic3-evidence-strength.md`;
>   ⛔ **勿与本轮 Q1 修复的事项混淆**:Q1 修的是「**组合 target 引用已删除文件 ⇒ 整条 target
>   跑不完 ⇒ 其后 4 条拓扑校验 + 装配闸 CLI 挂点全部从未执行**」(静默 20 天)⇒ 该项**已闭合**;
>   两者是**不同**的缺陷(前者 = 挂点未执行;后者 = 挂点已执行但判据族不全)。


## 12.9 证据档位与强度边界(`ADR-CEP-20` 决策 6 · change `cep-evidence-tier-declaration`)

> **一句话**:同一个「IC3 ✓ 通过」在**不同档位**上强度**天差地别** ⇒ 引用前**先问档位**。

| 档 | 载体 | 违例类证据强度 | 机器载体 |
|---|---|---|---|
| **0** | 拓扑级 E2E 装置(`StubCacheEndpointTLM` + `CohIfResponderTLM`) | **样本通路活性**(⛔ **非**语义判据) | `scripts/test/cep_full_green_run_check.sh` 的 **C1'** + `observation_keys.memory_ops_checked_addrs` |
| **1** | 模型级 `ConsistencyCompletionModel`(B4 的载体)—— ⚠️ **归属 = 实验 harness 面**(`test/cep_consistency_completion_model.hh`,仅 `test_cep_b4_evidence_device.cc` / `test_cep_experiment_emit.cc` 2 个测试调用方)⇒ **不在 07 号 §2 的 6 层运行时架构内** | **语义判据**(三负控 + 耦合探针 + watchdog 非空洞) | `ADR-CEP-06` SU#4 ② 六条非空洞性约束 |
| **2** | 协议级引擎(`include/tlm_legacy/cep/*_protocol_engine.hh`)+ tracker 侧簿记层 | **协议语义**(天花板) | ✅ **已落地两族**(`mesif` 引擎侧 + `tilelink_c` tracker 侧)⇒ **载体形态 / 覆盖范围 / 四条硬边界见 §12.10**;⏭ **不产 4 件套 run ⇒ 无 verdict / 无通过态** |

> **落点导航**(三面一致):**决策面** = `ADR-CEP-20` 决策 6 · **机器登记面** = `test/cep_e2e_run_tiers.json`(run 级)+ `test/cep_evidence_tiers.json`(观测级)· **架构文档侧载体** = `docs/architecture/07-coherence-exploration-platform.md` 的附录 SU 三则(2026-11-13 证据档位阶梯 / 2026-11-14 档 2 载体形态 / 2026-11-21 档 2 第二族)⇒ 读法约束以「**本节 + 该三则 SU + ADR 决策 6**」三面一致为准。

**两条义务(⛔ 引用一致性结论时不可省)**

1. **档位声明义务** —— 任何一致性断言**必须**声明档位与载体;⛔ **禁止跨档比较强度**(档 0 的 0 **不得**与档 1 的 0 并列引用);
2. **跨档聚合禁令** —— ⚠️ **对账注册表与报告词表不分档**:`test/cep_e2e_runs.jsonl` 里**唯一**的 `"ic3_verdict": "✓ 通过"` 是**档 0**;`ic3_verdict` 三态词表(`✓ 通过` / `❌ 违例 fail` / `⚪ 不适用`)**不含档位维度** ⇒ ⇒ **按 `hypothesis_id` 聚合 verdict 前,必须同读同条目的 `evidence_scope`**,⛔ 不得仅凭 verdict 计数。档位登记的机器面 = `test/cep_e2e_run_tiers.json` + `scripts/test/cep_e2e_reconcile_check.sh`(T1~T3 + T2b:每个档 0 run 必须落在 `declaration_required` 或 `grandfathered` 之一,⛔ 不得静默跳过)。⚠️ **档 2 走另一张表**(`test/cep_evidence_tiers.json` · **观测级**;⏭ 档 2 不产 run ⇒ 不入 run 级表)⇒ 见 **§12.10**。

**⚠️ 档 0 的口径(⛔ 随引用重复)**

- 本装置**无 sharer 语义** ⇒ **SWMR 违例结构上不可达**(喂料通路只调合法写 `write()`,`write()` 不累加 `swmr`)⇒ ⛔ **不产出 SWMR 检测力见证**;
- 写数据**恒 0** + home 只回显 ⇒ **无版本语义** ⇒ data-value 检查**无判别力** ⇒ ⇒ 该 0 是「**本装置无该形态**」的 0,⛔ **不得**表述为「已证明协议层无违例」,⛔ **不得**称「检测力已证」;
- ⇒ **一次通过态实例 ≠**「所有协议族 / 所有拓扑达成」;⛔ **不得**读成「B4 被推翻」(B4 由**档 1** 达成)。

**要看真判别力**:⇒ **档 2**(协议引擎不变量观测面)—— ✅ **已落地两族**(`mesif` 引擎侧 / `tilelink_c` tracker 侧)⇒ **载体形态 / 覆盖范围 / 四条硬边界 / 可覆盖性地图见 §12.10**;⏭ 档 2 **不产 4 件套 run** ⇒ 无 verdict ⇒ ⛔ **不得**宣称「档 2 已通过」。· 量级参照(首次落地切片评估)= `.rddf/reviews/cep-evidence-tier2-scale-assessment.md`。

---


📌 档 2(协议级)的**载体形态**与**读法边界** ⇒ **新 §12.10**

## 12.10 档 2(协议级)载体与读法(`ADR-CEP-20` 决策 5 / 6 · change `cep-evidence-tier2-minimal-slice`)

> **一句话**:档 2 = **协议级**;本仓的档 2 载体是「**协议级观测面 + 契约级断言**」,⭔ **不产 4 件套 run** ⇒ ⛔ **无 verdict / 无「通过态」**。

### 载体与登记面

| 项 | 值 |
|---|---|
| 观测面 | `include/tlm_legacy/cep/protocol_engine_base.hh` 的 `EventObservation`(per-event 原始事实,⛔ 无版本字段) |
| 落点 | `include/tlm_legacy/cep/mesif_protocol_engine.hh` 的两处:状态迁移(`apply_event` 入口,sharer 快照 = **迁移前**视图)+ 行数据装入(`on_completion` 装行**之后**) |
| 判据载体 | `test/test_cep_tier2_observation.cc`(判定在 **test 侧** ⇒ 实现侧只出事实) |
| 登记面 | `test/cep_evidence_tiers.json`(**旁挂**)· 闸 `scripts/test/cep_e2e_reconcile_check.sh` 的 **T4 / T5** |
| ⚠️ 与 run 档位表**分表** | `test/cep_e2e_run_tiers.json` 只登记 **run 级**档位;档 2 ⭔ 不产 run ⇒ 塞进去会逼出一个假 run 身份 |

### 怎么读一条档 2 结论(⛔ 四条硬边界)

1. ⛔ **档 2 无「通过态」** —— 不产 run ⇒ 无 verdict ⇒ 不得写「档 2 已通过」;
2. ⛔ **data-value 生产流恒 0** = 「**本装置无该形态**」⇒ 不得写「检测力已证」;
3. ⛔ **档 2 与档 1 正交**(协议引擎状态机与目录可见性 ↔ 完成域模型)⇒ 不得写「档 2 强于档 1」;跨档强度**不可比**;
4. ✅ **「不可判」≠「零违例」** —— 装配前提不成立(目录未接线 / 节点未映射到 sharer 位 / 层级越界)或观测被丢弃 ⇒ 判「**不可判**」。

### 档 2 的可覆盖性地图（⚠️ 推广前必查）

**推导规则**（⛔ 不是人工拍脑袋）：`tier2_applicable = (completeness == EXACT) && (!broadcast_fallback)`；`impl == 不参与` ⇒ 一律 false。
⚠️ **两个必要条件缺一不可** —— 只看 `completeness` 会把 `nvlink_4` 误判为适用。

| 实例 | tracker | `completeness` | `broadcast_fallback` | 档 2 适用？ |
|---|---|---|---|---|
| `mesif` | HierarchicalDirectory | EXACT | false | ✅ **已覆盖** |
| `tilelink_c` | TreeManager | EXACT | false | ✅ **可推广**（SUBTREE 聚合 · ⚠️ 需 L4 E2E 载体） |
| `nvlink_4` | BroadcastNull | **EXACT** | **true** | ❌ **无判别力** —— sharer 视图恒为全广播 ⇒ 「他人 sharer」恒非空 ⇒ **恒判违例**（⛔ 不是零违例） |
| `moesi_gpu` | SparseSnoopFilter | CONSERVATIVE | true | ❌ 保守多探 ⇒ **不能回答「没有其他 sharer」** ⇒ 判据会**假阳性** |
| `cxl_3_0_symmetric` | DcohSymmetric | CONSERVATIVE | true | ❌ 同上 |
| `chi_rnf` / `cxl_2_0` / `ualink_4` | 不参与 | — | — | ❌ 权限由副本携带 / software coherency ⇒ **无 sharer 跟踪** |

⚠️ **三个真源**：① 本表落点 = `test/cep_evidence_tiers.json` 的 `coverage_map` ② 实例面 = `include/tlm_legacy/cep/protocol_instances.json` ③ **caps 真源 = 代码** `include/tlm_legacy/cep/sharer_tracker.hh` 的 `kTrackerTraits`（JSON 是派生副本）⇒ 三者一致性由闸 `cep_e2e_reconcile_check.sh` 的 **T7a~T7d** 机检。
⛔ **本表不表示各族的证据强度已完成** —— 它只回答「档 2 的判据对谁是**有判别力**的」。

### 加一个新协议族时

观测面只依赖协议中立字段(`addr` / 事件码 / 迁移前后态 / 数据前后值 / sharer 快照 / 归因)⇒ **基类无需改动**;派生引擎只需:① 在状态迁移入口落一条 `transition` 记录 ② 在行数据写入点落一条 `fill` 记录 ③ 装配期核对「目录已接线 / 节点已映射到 sharer 位 / 层级在界内」⇒ 任一不成立即判「不可判」。

⚠️ **前置未知(全族推广前必须解决)**:sharer 位掩码当前只映射 **4 个节点** ⇒ 超出即静默失效 ⇒ 多节点族的 sharer 维度在**数据表示**上就不可承载 ⇒ 属**能力缺口**,非工时问题。

### 关联

`ADR-CEP-20` 决策 5 / 6 · `docs/architecture/07-coherence-exploration-platform.md` 的 `Status Update 2026-11-14` · `openspec/specs/cep-evidence-tier2-observation/spec.md` · `test/cep_evidence_tiers.json` · `scripts/test/cep_e2e_reconcile_check.sh`(T4 / T5)
