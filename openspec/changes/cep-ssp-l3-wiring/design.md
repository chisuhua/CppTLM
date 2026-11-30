# cep-ssp-l3-wiring · Design

> **本文由执行该 change 的 agent 撰写**（per rdd-builder 的 owns 边界：`design.md` **不由** rdd-builder 生成）。
> **范围**：S1 = SSP 运行期消费（L3）的**机制侧**最小闭环。⛔ 产物层判定面（`judgeability` 三载体 + 冻结面五步链）属 **S2**（`cep-ssp-l3-judgeability`）。
> **架构锚点**：`ADR-CEP-24` SU 第八则（L1/L2/L3 · L3 ⟹ L2 · L2 ⇏ L3）· `ADR-CEP-24` SU#9（V-24-18/19/20）· `ADR-CEP-06` SU#13 · `ADR-CEP-07A` SU 2026-11-26（协议名例外集 ①②③）· `ADR-CEP-12` §11 · `ADR-CEP-20` 决策 6。
> **用户裁决（2026-11-30）**：F6 ① 作用域 = **(b)** 扩到 user-defined 生产路径 · 形态 = **`SspDrivenProtocolEngine` 自身**。

---

## D-1 · 问题陈述（为什么今天是「假绿」）

`configs/cep_ssp_soc_minimal.json` 写着 `params.ssp_id` / `params.event_map_ref`，`cpptlm_sim` 加载它 **rc=0**。绿不是因为接线对，而是因为**没人读这两个键**：

| 环节 | 现状 | 证据 |
|---|---|---|
| 参数是否被消费 | **否** | `SspDrivenProtocolEngine` 无 `on_config_loaded()` 覆写 ⇒ 不调 `load_param` ⇒ 键**未登记为已消费** |
| 未知键是否报错 | **否** | 该类型不在 `include/core/param_admission.hh` 准入表 ⇒ `include/core/sim_object.hh:521-522` 提前 return ⇒ 整个未知键检查**不生效** |
| 引擎是否可用 | **否** | `set_ssp_tables()` 生产调用方 = 0（仅 `test/test_cep_ssp_driven_engine.cc:137`）⇒ `ready() == false` |
| 事件映射是否存在 | **否** | `include/tlm/cep/ssp_event_maps.json` 的 `maps: {}` ⇒ 注入必 `SSPENG-01` |

⇒ **三条独立的失效**：① 参数不消费 ② 未知键不报 ③ 无注入点。本 design 逐条给出落点。

---

## D-2 · 注入点算法（核心决策）

### D-2.1 落点 = `src/core/module_factory.cc` 的 **Step 7.5 桥绑定步**

选它而不是新增装配阶段，理由是它**已持有三样必需输入**：

| 输入 | 已有来源 | 缺口 |
|---|---|---|
| 实例声明（含 `protocol_version`） | `decl` = `parse_channel_declaration_from_config(final_config)`（`:979-980`）⇒ **尊重** `cep.protocol_instances` ⇒ user 声明源亦生效 | `DeclaredInstance` **不解析** `protocol_version` ⇒ 见 D-3 |
| 合并后的 SSP 声明面 `ssps_doc` | IAG 执行臂 `:218-246` 已加载 | ⚠️ **`iag_inputs` 是该 `if` 块的局部变量 ⇒ 到 Step 7.5 已失效** ⇒ 见 D-2.2 |
| 桥 → 模块的挂载关系 | `cep.bridges[].modules`（`:1108-1143` 已在遍历） | — |

### D-2.2 `ssps_doc` 提升为函数作用域（零二次读盘、零双实现）

`ModuleFactory::instantiateAll` 跨 `:156`~`:1554` ⇒ Step 0.26（`:218-246`）与 Step 7.5（`:1047-1142`）**同函数** ⇒ 把 `ssps_doc` 提到函数作用域即可跨步传递。

⛔ **不**在 Step 7.5 重新调用 `load_instance_assembly_inputs` —— 那会二次读盘，且**加载规则的唯一实现**（`include/tlm/cep/instance_assembly_loader.hh:79`）虽仍是同一份，但**重复解析**会把「配置错误」与「不可读」两种归因混在同一处（该 loader 的注释已把二者刻意区分）。

### D-2.3 触发条件 = **桥实例的 `protocol_version` 形态**（⛔ 不是 `params.ssp_id` 非空）

```
for each bridge b in config["cep"]["bridges"]:
    inst = decl.instances[b["protocol_instance"]]            # 已存在性校验
    ssp_id = ssp::user_protocol_version_target(inst.protocol_version)
    if ssp_id.empty():                                       # ⛔ 非 user-defined ⇒ 不在本 change 作用域
        continue                                              #   ⇒ 不注入、不红、但可观测（D-2.5）
    for each module m in b["modules"]:
        eng = dynamic_cast<SspDrivenProtocolEngine*>(instances[m])
        if eng == nullptr: continue
        if eng.ssp_id() != ssp_id:                            # 跨一致性 ⇒ 装配期红
            → 红（签名：[SSP-L3] ssp_id mismatch）
        ev = read_json_file(eng.event_map_ref())              # ⛔ 引擎不读文件（既有纪律）
        if !eng.set_ssp_tables(ssps_doc, ev, ssp_id, &err):   # fail-closed
            → 红（签名：[SSP-L3] <SSPENG-xx> + detail）
        mark_injected(eng)
```

⚠️ **为什么不用 `params.ssp_id` 非空作触发**：`configs/cep_ssp_soc_minimal.json` 的实例是 `mesif`（`protocol_version: "mesif-1.0"` ⇒ 非 `user:` 形态）⇒ 若按 `params.ssp_id` 触发，它会被注入 ⇒ `event_map` 无 `mesif_ssp` 条目 ⇒ `SSPENG-01` ⇒ **由绿转红** ⇒ 违反「既有 6 协议 / repo-derived SSP 零行为变更」。

⚠️ **为什么不用引擎自己的 `params.ssp_id` 判形态**：引擎的 `params.ssp_id` 是**裸 id**（`mesh_cap_ssp`），`user:` 前缀只出现在**实例声明的 `protocol_version`** 里 ⇒ 形态判定**必须**在实例侧。

### D-2.4 跨一致性（防「桥绑 A、引擎跑 B」）

`eng.ssp_id()`（裸 id）必须 == `ssp::user_protocol_version_target(inst.protocol_version)`（裸 id）⇒ 不一致 ⇒ **装配期红**。

⛔ 复用 `ssp::user_protocol_version_target`（`include/tlm/cep/ssp_loader.hh:315`）—— `test_cep_schema.cc` 有「生产层至多一处 `user:` 判定」判据 ⇒ **禁**在 `module_factory.cc` 里复制前缀判定。

### D-2.5 出口分类由**注入点**负责（⛔ 引擎不猜）

引擎**不知道**自己是否在 L3 作用域内 ⇒ 四类出口的判定必须由持有实例声明的注入点做：

| 类 | 判定 | 引擎侧动作 | 是否红 |
|---|---|---|---|
| ① 未注入 | 引擎的 `params.ssp_id` ∈ 本 config 的 user-defined 桥 ssp_id 集合，但该引擎**未**出现在任何 user-defined 桥的 `modules` 里 | `++not_injected_` | **是**（接线错误） |
| ② flow 未声明 | `event_map.maps[ssp_id]` 缺该 flow | `++flow_undeclared_` | 否（计 `undecidable`，属 S2） |
| ③ 空事件序列 | 该 flow 的键值是空数组 | `++empty_sequence_` | 否（合法 no-op） |
| ④ 不在 L3 作用域 | 引擎的 `params.ssp_id` ∉ 本 config 的 user-defined 桥 ssp_id 集合 | `++out_of_scope_` | 否（⛔ 但**不静默**） |

⇒ 引擎需暴露 `mark_not_injected()` / `mark_out_of_scope()` 两个**显式标记**入口（⛔ 不是 `set_ssp_tables` 的重载 —— 该签名是既有测试面，不得改）。

### D-2.6 收尾 post-pass

Step 7.5 的桥遍历结束后，对**全部** `SspDrivenProtocolEngine` 实例做一次归类：

```
U = { ssp::user_protocol_version_target(inst.protocol_version) | inst ∈ decl.instances, 形态为 user: }
for each engine e:
    if e.injected(): continue
    if e.ssp_id() ∈ U:  e.mark_not_injected();  → 红（接线错误）
    else:               e.mark_out_of_scope()  # 不红，但可观测
```

⚠️ 归类**只用** `params.ssp_id`（裸 id）与 `U` 的比对 ⇒ **不依赖**引擎是否被某个桥挂载 ⇒ 可判定。

---

## D-3 · `DeclaredInstance` 补 `protocol_version`（schema 零变更）

`include/tlm/cep/channel_dependency_graph.hh:229-245` 的结构体**没有** `protocol_version` 字段，`:278-285` 的解析函数也不读它 ⇒ D-2.3 / D-2.4 拿不到 `user:<ssp-id>`。

⇒ **补 1 个字段 + 1 行解析**（`detail::json_string_or(j, "protocol_version")`）。

⚠️ **schema 侧零变更**：`include/tlm/cep/protocol_instance.schema.json` **已 `required`** `protocol_version`（且该文件在 M1 冻结面）⇒ 本改动**不触**五步链。

---

## D-4 · 引擎侧改动（`include/tlm/cep/ssp_driven_protocol_engine.hh`）

| 改动 | 形态 | 理由 |
|---|---|---|
| `on_config_loaded()` 覆写 | `load_param("ssp_id", ssp_id_)` + `load_param("event_map_ref", event_map_ref_)`（**无默认值 ⇒ 必填**） | 「读取即声明」范式（`ADR-X.17` D-1）· 参照 `include/tlm/cep/cohif_responder.hh:117` 的 `load_param_opt` 用法（此处**要必填** ⇒ 用 `load_param`） |
| 4 个出口计数 | `not_injected_` / `flow_undeclared_` / `empty_sequence_` / `out_of_scope_` + 访问器 | V-24-18 引擎侧 |
| 洞命中族 | `violations_`（**唯一**族，搬运解释器 `violation_count`） | V-24-19 引擎侧 |
| ⛔ **不设** `internal_errors_` 族计数 | `:235`（载荷越界）/ `:250`（解释失败）在引擎路径下**静态不可达**（`check_event_map` 强制键集 == 载荷域全组合 ⇒ 键必在域内；解释失败要求事件名不在声明面 ⇒ 注入期已拒）· per `ADR-CEP-24` AC-2「⛔ 不得为其配族计数」 | 死指标反模式 ⇒ 改为**静态断言**（分支存在 + 计数恒 0） |
| `on_address_resolve` 的 `coherent` | ⛔ 不得**无条件**写 `true`（`ADR-CEP-24` SU#9 AC-1 第 ④ 类）⇒ 无声明依据时写 `false` | 无据一致性断言 |
| `dispatch()` 的 flow 未声明分支 | 原为静默 `return` ⇒ 改为 `++flow_undeclared_` 后 return | V-24-18 ② |
| `dispatch()` 的空序列分支 | 原为静默 `return` ⇒ 改为 `++empty_sequence_` 后 return | V-24-18 ③ |

⛔ **不改** `set_ssp_tables(...)` 的签名（既有测试面）。

---

## D-5 · user 事件映射落点 = `configs/cep_event_maps/user/`（免授权区）

| 候选 | 判定 |
|---|---|
| `include/tlm/cep/ssp_event_maps.json` | ❌ 该文件在**通用层** ⇒ 写入协议标识符会与 `ADR-CEP-07A` SU 的例外集完整表述（①②③）**口径不一致**；且它自述「真值必须来自手写引擎 dispatch 的逐条转写」，而 user 协议**无手写孪生件** ⇒ 语义不同源 |
| `configs/cep/user/` | ❌ 该目录每件必须是**完整 SSP 声明文档**（`ssp_config_surface` 的 `resolve_dir` 会逐件解析）⇒ 放映射件 ⇒ 红 `SSPCFG-02/06/11` |
| **`configs/cep_event_maps/user/`** | ✅ **新免授权区**（与 `configs/cep/user/` 同构）· **不被** `ssp_config_surface` 扫描（它只扫 `cep.ssps` 指向的根）· schema 复用 `cep-ssp-event-maps/v1`（`additionalProperties` 自由 ⇒ 任意 `ssp_id` 键合法）⇒ **零新 schema、零 schema 变更** |

⇒ `params.event_map_ref` 指向该目录下的 `mesh_cap_ssp.events.json`。

⚠️ **路径解析基准**：与 `load_instance_assembly_inputs` **一致** = 相对 **CWD**（该 loader 的既有口径）⇒ 禁另立一套。

⚠️ **同名冲突**：`event_map` 的键是 `ssp_id` ⇒ 若将来 `std/` 与 `user/` 出现同名 `id` ⇒ `SSPCFG-09` 先红（声明面）⇒ 映射侧随后也应红 ⇒ 本 change 不新增同名判定（继承声明面的唯一真源）。

---

## D-6 · L3 最小载体（3 模块 · 照既有同型先例）

| 模块 | 类型 | 角色 |
|---|---|---|
| `w` | `StubCacheEndpointTLM` | 驱动端（sink 谓词要求） |
| `ssp0` | `SspDrivenProtocolEngine` | **引擎**（带 `params.ssp_id` / `params.event_map_ref`） |
| `home` | `CohIfResponderTLM`（`emit_completions: true`）| 应答端（sink 谓词要求） |

- `cep.bridges[0]` = `cohif_noc`，`protocol_instance` = `mesh_cap`（`configs/cep_instances/e2e.json` · `family: user-defined` · `protocol_version: user:mesh_cap_ssp`），`modules` = `["w", "ssp0", "home"]`（引擎与端点**同桥同 `bridge_id`**）
- 连接：`w.1 → home.0`（带延迟，业务腿）+ `home.0 → w.1`（回程）+ `ssp0.0 → home.1`（**观测腿** ⇒ 引擎在流量路径上收到 CohIf 消息 ⇒ `dispatch()` 真被调用）

⚠️ **形态先例**：`configs/cep_chi_rnf_e2e_b.json`（`w` + `ChiRnfProtocolEngine` + `home` 三模块 + 引擎进桥 `modules` + 一条观测连接）⇒ **照抄形态**，⛔ 不造第四族拓扑。

⚠️ **sink 谓词**：`include/tlm/cep/e2e_metrics.hh:138` = `has_driver && has_responder && user_defined_bound` ⇒ 载体**必须**同时含 `StubCacheEndpointTLM` + `CohIfResponderTLM` + user-defined 桥 ⇒ 否则 sink 走 `absent` ⇒ S2 的 `judgeability` 永不产出。

---

## D-7 · S1 / S2 切分（metis 建议）

| | S1（**本 change**） | S2（`cep-ssp-l3-judgeability` · 待立项）|
|---|---|---|
| 内容 | 准入 + param 声明 + 注入 + 出口计数 + 载体 + 一条命令 | `judgeability` 三载体 + 冻结面五步链 + spec 增量 + 文档 |
| 冻结面 | **零变更** | `experimental/metrics.schema.json` · `tools/render_report.py` / `run_sweep.py` / `ab_compare.py` · `openspec/specs/cep-ssp-runtime/spec.md` |
| 可独立验收 | ✅ | ✅ |
| L3「达成」 | ⛔ **不得**宣称（V-24-19 的产物面部分在 S2）| 与 S1 合流后方可 |

---

## D-8 · 零冻结面自证（本 change 的硬约束）

⇒ AC 形态：**`git diff --name-only` ∩ `FROZEN_GLOBS` = ∅**（可机判）。

⚠️ `include/tlm/cep/protocol_instance.schema.json` 在冻结面 ⇒ 本 change 对它**零变更**（只改 C++ 结构与解析，见 D-3）。

⚠️ 本 change 会新增 `openspec/changes/cep-ssp-l3-wiring/` ⇒ **归档时**合并出 `openspec/specs/cep-ssp-runtime/spec.md` 的增量 ⇒ 该 main spec **在**冻结面 ⇒ **归档期**必触五步链（与「实施期零冻结面」不矛盾 —— 两个阶段分开）。

---

## D-9 · 边界与不做

- ⛔ **不设** `internal_errors_` 族计数（D-4）· ⛔ 不改 `set_ssp_tables` 签名
- ⛔ **不扩**既有 6 协议（F6 ① = (b)）· ⛔ **不删**手写面
- ⛔ **不改** `configs/cep/std/*`（M1 冻结面）· ⛔ 不改 `include/tlm/cep/ssp_event_maps.json` / `.schema.json`
- ⛔ **不改** SYN-2 / SYN-3 的入库交付物（`configs/cep_ssp_soc_minimal.json` / `configs/cep_ssp_e2e.json`）
- ⛔ **不解决** F7（决策 6.2 对无手写孪生件不可满足）· ⛔ **不预判** `SYN-D2b`
- ⛔ **零时序**（属 S2 · `ADR-CEP-25`）· ⛔ **不升档**（档 0）
- ⛔ **不写** `judgeability`（S2）· ⛔ **不改** `cep_e2e` sink
- ⚠️ **登记不解决**：`state_` 是无界 `std::map<uint64_t,string>`（引擎实例成员）⇒ 大量地址访问会增长
