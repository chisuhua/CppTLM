# cep-ssp-e2e-demo 设计（P1）

> 口径：本文件只记**实施决策**（选了什么、为什么不选别的、代价是什么）。判据真源 = `proposal.md` 的 `## Acceptance`（23 条）+ delta spec 的 Requirements。

## §D-1 生成器写面：显式白名单 + 「声明 vs 事实」拆分

**问题（实测）**：`tools/ssp_gen_topology.py` 把 `params.ssp_id` / `event_map_ref` 写到 `skeleton.modules[*]` **每个**模块。6 模块骨架里 `TrafficGenTLM` / `CohIfNICTLM` / `CohIfResponderTLM` / `CepMeshInterconnect` 都在 `include/core/param_admission.hh` 的**已准入**表 ⇒ 未知键抛 `ParamValidationError` ⇒ `cpptlm_sim` rc=1（剥掉后 rc=0）。

**决策**：模板新增**可选**键 `ssp_capable_modules: [<模块名>]`（严格白名单）：
- 生成器**只**给这些模块写两键；缺省（键不存在或空数组）⇒ **一个模块都不写**；
- `[GEN-07]`：非数组 / 元素非字符串 / 重名 / 不在骨架；
- `[GEN-08]`：模板出现**未知顶层键**（含拼错的 `ssp_capable_module`）⇒ 红（⛔ 不得静默零写）；
- provenance 拆两面：`writes`（**声明**：4 条可写字段，原样保留）+ `applied`（bool：是否真的写了模块参数）+ `targets`（实际写入的模块名列表）⇒ 闸可断言关系式而非"看起来一致"。

**为什么不复用 `protocol_slots[*].modules`**：那是**桥挂载目标**（`w` / `home` 是已准入类型，写 `ssp_id` 必炸），与「谁能吃 SSP 参数」是两个维度。混用即制造隐式耦合，且会让「加一个桥挂载目标」意外改变参数写面。

**为什么不校验模块类型**：生成器是 Python，没有类型注册表；在 Python 里维护一份「哪些类型已准入」= 第二真源。改由**生成后装配冒烟**（`cpptlm_sim <out> --cycles 0`）暴露——一条命令、零真源。

**代价**：模板作者必须显式声明白名单；老模板（`minimal_ssp_soc`）需补一行，否则重生成会把 `ep0`/`ep1` 的 `ssp_id` 丢掉 ⇒ 由 G1/G13 在下一条兜住。

## §D-2 通用 `ExperimentSink`：把「实验产物」从「仿真器」里解耦

**决策**：新增 `include/experiment/experiment_sink.hh`（header-only）：

```cpp
struct ExperimentContext {  // 由 main.cpp 填
    std::uint64_t total_cycles = 0;
    std::string config_path;
    const std::unordered_map<std::string, std::unique_ptr<SimObject>>* instances = nullptr;
};
using ExperimentSinkFn = void (*)(const ExperimentContext&, nlohmann::json& metrics,
                                  nlohmann::json& sim_config);
void register_experiment_sink(std::string_view name, ExperimentSinkFn fn);  // 幂等
void run_all_sinks(const ExperimentContext&, nlohmann::json& metrics, nlohmann::json& sim_config);
void write_experiment_dir(const std::string& dir, const nlohmann::json& metrics,
                          const nlohmann::json& sim_config);  // 原子写 2 件
```

- `src/main.cpp` 只做三件事：`--experiment-dir` 解析 → 跑完仿真后 `run_all_sinks(...)` → `write_experiment_dir(...)`。**⛔ 不 include `tlm/cep/**`**。
- CEP 侧注册放 `include/tlm/cep/e2e_metrics.hh`，并由 `include/chstream_register.hh`（main.cpp 已 include）触发一次静态注册 ⇒ 用 `REGISTER_EXPERIMENT_SINK(cep_e2e, cpptlm::cep::contribute_e2e_metrics)` 风格的自注册变量。

**为什么不做成「main.cpp 直接查 CEP 计数器」**：main.cpp 是**协议无关**的通用入口（今天只依赖 `metrics/streaming_reporter.hh`）。把一个 demo 的域知识焊进去，会让后续每个实验都改通用入口。

**代价**：静态注册顺序依赖 TU 链接（`chstream_register.hh` 在 main.cpp 的 TU 里被 include ⇒ 同 TU 静态初始化，顺序安全）。

## §D-3 CEP collector 的口径（`protocol_path_msgs` / 13 必纳 / 档位）

**决策**：
- `protocol_path_msgs = Σ CohIfResponderTLM::counters().requests_consumed + Σ StubCacheEndpointTLM::counters().net_completions_in`
  —— 单位是**消息**（请求到达 + 完成回到），**⛔ 不是事务数**、**⛔ 不用 `CohIfNICTLM::flits_received()`（flit 级）**。
  分向值落 `observation_keys.protocol_path_msgs_by_direction = {"requests_consumed": N, "net_completions_in": M}` ⇒ 断言可**分别**要求 > 0（防 `emit_completions:false` 时加总仍绿）。
- 13 必纳 **全** `not-collected` + `_not_collected` 逐项原因（⛔ 不写裸 0）；
- `_measured = ["total_cycles", "protocol_path_msgs"]`（**恰**两项）；
- `total_cycles` = main.cpp 实际推进的周期数（**不是** `--cycles` 入参的复制）；
- `simulation_mode: "functional"`（零时序）· `verification_mode: "sampled"` · `hypothesis_id: "H9"`；
- `verification_scope` 逐项点名：「tick 数、**非**模型测得延迟」「SSP 仅生成期生效、**运行期无消费者**」「⛔ 不承诺语义（活性 / 无死锁 / 一致性 / 兼容性）」；
- `preregistration_deviation = {"key": "total_cycles", "reason": "H9 的 out_of_scope 含该键；本 run 实测它 ⇒ ⛔ 不得据此宣称 H9 预注册结论"}`。

**为什么不新登记一个 hypothesis**：`experimental/preregistration.json` 在冻结集 ⇒ 改它要五步链；H9 的 13 项 `out_of_scope` 已覆盖本 run 的 `not-collected` 集合，机器闸（`render_report.py` 三支判据）可直接通过 ⇒ 用**显式偏离声明**而不是改冻结面。

**取舍**：`total_cycles` 实测虽与 H9 的 out_of_scope 矛盾，但 out_of_scope 的语义是「**允许**未采集」，不是「禁止实测」；写偏离声明是为了让读者不被「H9 预注册」误导。

## §D-4 洞检：**静态逐格**，不依赖事件映射

**决策**：`examples/cep_ssp_hole_check.cc` 对声明面做**全域**检查：

```
for state in states: for event in events: r = interpret_ssp(doc, ssp_id, state, {event})
declared_cells = states × events ; checked_cells = 实际解释的格数 ; holes = 命中 `judgeable == false`
```

- 输出 JSON：`{"ssp_id":..., "declared_cells":N, "checked_cells":N, "holes":[...]}`；
- `checked_cells == declared_cells && declared_cells > 0 && holes == []` ⇒ rc=0；否则 `SSPE2E-01`（洞）/ `SSPE2E-02`（声明或实例不可解析）/ `SSPE2E-03`（参数误用：未给出 user-defined 实例等）。

**为什么不用 `ssp_event_maps.json`**：该文件自述「真值必须来自**手写引擎 dispatch 的逐条转写**」。用户自定义协议**没有**手写 dispatch 可转写 ⇒ 填表 = 凭空发明语义胶水；且 `maps` 目前为空表，依赖它会让判据**零流 ⇒ 空真**。

**判别力**：正控 = A 形态 9 格全定义 ⇒ 任意事件序列不命中洞（这是**声明面**性质，与 trace 无关）；反向 fixture = 临时副本把一格改 `null` ⇒ 必命中 `SSPE2E-01`（写在 `scripts/test/cep_ssp_e2e_check.sh` 里，见 §D-5）。

## §D-5 一条命令的三模式（禁止自证路径）

| 模式 | 写盘 | 做什么 | 用在 |
|---|---|---|---|
| `--run [--out DIR]` | 写 | 生成（`--check` 前置：产物必须**已存在且未漂移**）→ 洞检 → `cpptlm_sim --experiment-dir` → `trace.h5` + `report.html` → 断言 | 本地/CI 出证据 |
| `--verify-committed` | **零写盘** | 对**入库**产物重跑 5 类断言（4 件套 / 指标口径 / 档位 / IAG / 未漂移）| ctest、PR 复查 |
| `--reproduce` | **仅 scratch** | 在 `mktemp -d` 重跑并断言 `metrics.json` / `simulation_config.json` **字节相同** | 可复现性证明 |

**为什么 `--run` 里不允许「生成 → 立刻 `--check` 自己刚写的文件」**：那永远绿。`--check` 只作为**前置门**（产物必须已在库中且与模板/SSP 一致），生成动作单独由 `--run` 触发写入**证据目录**。

**前置检查**（三模式共用）：仓根 CWD（`_norm_rel` 与 `protocol_instances` 都按 CWD 解析）· `build/bin/cpptlm_sim` 可执行 · `python3 -c "import h5py"` 可用 ⇒ 缺则给出**可执行修复命令**（`./build.sh` / `pip install h5py`）后非零退出。

## §D-6 声明面资产：user SSP 取 **3 态能力协议**

| 资产 | 内容 | 为什么 |
|---|---|---|
| `configs/cep/user/mesh_cap_ssp.json` | `id: mesh_cap_ssp` · `source: user_defined` · states `none/read_cap/write_cap` · events `Cap/Grow/Prune`（**14 锚**，无 `architect_approval` 负担）· 9 格**全定义** · `perm = [none, read, unique]` · `basis_kind` 全 `structural` · `basis_pending` 全 `false` | `Cap/Grow/Prune` 是**权限转移**语义（`event_alphabet.hh:16,49-52`，无 canonical flow）⇒ 不是任何已知缓存协议的改名件 ⇒ `source: user_defined`（定义 = 用户自创、**无外部来源**）成立 |
| `configs/cep_instances/e2e.json` | `{"instances":[{id: mesh_cap, family: "user-defined", protocol_version: "user:mesh_cap_ssp", adapter: "cohif_noc"}]}` | `[IAG-09]` 要求三方一致；`[IAG-10]` 要求该 SSP 自述 `source: user_defined`。⛔ 不动 ArchForge 派生的 `protocol_instances.json`。⚠️ **为什么落子目录而不是 `configs/cep_e2e_instances.json`**：C6 对账闸把**根级 `configs/cep_*.json` 全量**当作「拓扑 config 清单」逐条跑装配闸 ⇒ 实例声明源放在根级会被它当成拓扑去校验（必红）；子目录既避开该口径，又与 `configs/cep/{std,user}/` 的目录形态同构 |
| `configs/cep_templates/ssp_e2e_mesh.template.json` | 6 模块骨架（`tg` / `w` / `home` / `nic_a` / `nic_b` / `fabric`）+ 1 slot `{bridge: cohif_noc, instance: mesh_cap, modules: [w, home]}` · `ssp_capable_modules: []`（骨架里**没有**吃 `ssp_id` 的模块）| 桥挂载目标只能是覆写了 `attach_protocol_bridge` 的模块（`StubCacheEndpointTLM` / `CohIfResponderTLM`）；`w` / `home` 两者都满足 |
| `configs/cep_ssp_e2e.json` + `.provenance.json` | 生成物（入库）| 供 `--verify-committed` 与 C6 对账；`provenance` 的 `ssp_file` 指 `configs/cep/user/mesh_cap_ssp.json` |

**为什么不用 4 态**：4 态 + 读写驱逐 ≈ MSI/MESIF 改名件 ⇒ `source: user_defined` 变**伪声明**；且真实 4 态协议必有合法洞 ⇒「洞命中 = 0」从**全域性质**退化为**某条 trace 上成立**。

**⛔ 明确不做**：不在运行期把 `params.ssp_id` 注入 `SspDrivenProtocolEngine`（`set_ssp_tables()` 无生产调用方）；`cohif_noc` 桥承载的是 **CohIf 降维**语义，与本 SSP 无运行期关系。

## §D-7 台账与档位（档 0）

- `metrics_path` = `experimental/run-2026-11-29-ssp-e2e/metrics.json`（`.gitignore` 只放开 `run-*/{metrics.json,simulation_config.json}` ⇒ 这两件可入库；`trace.h5` / `report.html` **不入库**，文档须写明）；
- jsonl 行必含 `run_id` / `config_sha256` / `metrics_sha256` / `metrics_13` / `verification_mode` / `verification_scope` / `ic3_verdict`（= `⚪ 不适用`，两违例类均 `not-collected`）/ `hypothesis_id` / `topology_tag` / `evidence_scope`；
- `run_tiers` 登记 `0` + `declaration_required` 加该 `run_id`；
- ⛔ 不宣称拓扑级全绿 ⇒ 不动 `docs/architecture/07-*.md`。

## §D-8 可复现的边界

- **CWD 必须仓根**：`tools/ssp_gen_topology.py::_norm_rel` 与 `instance_assembly_loader` 的显式声明源都按 CWD 解析 ⇒ 换目录产物字节会变。
- **幂等延伸到产物层**：同一份拓扑 + 同一 `--cycles` ⇒ `metrics.json` / `simulation_config.json` 字节相同（`--reproduce` 断言）。⚠️ 若 `provenance.git_rev` 之类字段进入产出，必须先剔除或固定——**本设计的产出不含 git rev**（`simulation_config` 只含档位/偏离/scope，见 §D-3）。
- **h5py**：`trace.h5` 由脚本用 `h5py` 写 run 摘要（`grain=run-summary`，⛔ 不冒充 cycle-level），沿用 `scripts/test/cep_experiment_run.sh::emit_trace` 的形态（`scripts/cep/` 侧独立实现以免与测试脚本耦合，两处注释互相指向）。

## §D-9 归档期的冻结面（**+1**，与立项时的初判相反）

`docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json` 的 glob 含 `openspec/specs/cep-*/spec.md` ⇒ 归档合并出的 `openspec/specs/cep-ssp-e2e-demo/spec.md` **命中冻结面** ⇒ 归档时必须跑**一次五步链**：

```
Entry（含 `- 冻结面新增 `openspec/specs/cep-ssp-e2e-demo/spec.md`:<理由>` 声明行）
  → 产物 commit → cep_freeze_check.sh --update --authorized-by "Entry #N"
  → 清单单独 commit → 无参复验 rc=0（artifact_count +1）
```

⚠️ 立项 Entry #568 曾写「无五步链」—— **以本条与归档 Entry 为准**（台账 append-only，不回改 #568）。

## 风险与对策

| # | 风险 | 对策 |
|---|---|---|
| R1 | 生成物 `configs/cep_ssp_e2e.json` 与模板/SSP 漂移 | G17：`--check` 零写盘；`--verify-committed` 复查 |
| R2 | 6 模块骨架零流量（`num_requests=0` / `--cycles 0`）⇒ `protocol_path_msgs == 0` | 断言 `> 0` 且**双向各自** `> 0`；失败信息给出可读原因（⛔ 不除零崩溃） |
| R3 | `emit_completions:false` 下请求有、完成无 | §D-3 的双向断言 |
| R4 | 证据目录残留上次产物 ⇒ 4 件套断言被旧文件满足 | `--run` 先清空证据目录的 4 件（对齐 `cep_experiment_run.sh:149-153`） |
| R5 | `trace.h5` / `report.html` 被 gitignore 静默忽略 | 文档写明「入库 2 件 + 运行期 2 件」；`--verify-committed` **不要求**这两件入库 |
| R6 | CWD 不是仓根 ⇒ 生成物路径漂移 / 装配 SKIP | §D-8 前置检查（硬失败） |
| R7 | user SSP 被 `cep_ssp_check.sh` 判红（锚集 / 无锚占比） | 只用 14 锚，不写私有事件 ⇒ 无锚占比 = 0 |
