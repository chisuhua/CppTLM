# cep-ssp-e2e-demo
**优先级**: P1


## Why

**用户承诺（今天兑现不了的那一句）**：SYN-1 让「放一个 json」成为合法动作，SYN-2 让「SSP → 拓扑」成为可生成动作，但**没有任何一条命令能证明"生成出来的东西真能跑"**：

> 今天要得到一次「SSP 参与的 4 件套」证据，需要手工拼 4 步 —— 调 Catch2 用例落 2 件、手工用 `h5py` 补 `trace.h5`、手工跑 `render_report.py`、手工核对计数。且 4 件套的**产出者是测试用例**，不是仿真器 ⇒ 一旦有人问「这是仿真跑出来的吗」，答案是否。

本 change 把这条链收敛为 **`bash scripts/cep/ssp_e2e_run.sh --run` 一条命令**：生成 → 洞检 → **仿真器**跑 → 4 件套 → 断言，并留下**可复查**（`--verify-committed`）与**可重放**（`--reproduce`）两条命令。

**为什么必须同时修生成器**：写面过宽不是风格问题 —— 它让「6 模块骨架 + SSP 绑定」这个组合**装配不上**（实测 rc=1）。不修 T3.0，必达-6 的骨架根本起不来。

**为什么边界清晰**：本 change 交付的是**通路活性 + 声明面完整**（档 0），⛔ 不是协议语义正确性；SSP 在运行期**零消费者**这一点会写进 `verification_scope` 与文档，⛔ 不让读者误以为「跑了就证明协议对」。

| 依据 | 内容 |
|---|---|
| objective `obj-cep-ssp-driven-pipeline` §4.4 | SYN-3 的**权威范围输入**：6 模块骨架 / 一条命令 / 4 项断言 / 3 条命令 + 期望输出（⛔ 本 change 不重裁其取舍）|
| 同上 · `SYN-D3`（v2 键义分离）| `total_cycles` **实测**（= 仿真 tick 数，⛔ 非模型测得延迟）· `total_transactions` / `transactions_per_cycle` / 5 延迟分位 / 3 stalls / 2 violations 全 `not-collected`（键义 = **完成事务总数**，`ADR-CEP-06:57`；flit 计数 ⛔ 不得冒充）· 新增附加键 `protocol_path_msgs` 实测 > 0 |
| `ADR-CEP-24` 决策 6 | 交付终点 = 用户自定义实例**能被装配** + **能被实验**（4 件套）+ 稳定态语义**逐格可审** + **可与既有手写 spec 逐格对账**（V-24-2）。⚠️ V-24-2 **已落地**（`test/test_cep_ssp_declaration.cc:84-146` 逐格比对 transition / perm / `basis_kind` / `basis_pending`；`test/test_cep_ssp_runtime.cc:169` 掩码形态）⇒ 本 change ⛔ **不重复**该判据 |
| `ADR-CEP-24` 决策 6.1 + V-24-11 | 洞命中 ⇒ **显式违例计数 + 该次实验判「不可判」**（⛔ 不静默跳过 / 不 panic）⇒ 本 change 的「洞命中 = 0」是**全域静态**判据，不是抽样 |
| `ADR-CEP-24` 决策 4 + SU 2026-11-27 | 协议级 `source: user_defined`（值域恰 1 值，`ssp_loader.hh` E15 兜底）；`[IAG-09]` = 实例三方一致性 · `[IAG-10]` = 该实例的 SSP 必须自述 `source: user_defined` |
| `ADR-CEP-20` 决策 6 | 档位词真源：`0` = 拓扑级 E2E 装置（样本通路活性，⛔ 非语义判据）⇒ 本 change 只登记**档 0**，⛔ 不宣称拓扑级全绿（⇒ **不动** `docs/architecture/07-*.md`）|
| `ADR-CEP-06` IC1 / SU#1 §② | 每次实验 4 件套；「实测 0」与「未测量」必须在**数据层**可区分（`not-collected` + per-metric 原因，禁裸 0）|
| `ADR-CEP-12` 裁决① | `include/tlm/cep/protocol_instances.json` 是 ArchForge 派生副本 ⇒ ⛔ 本 change **不动**该文件；user-defined 实例走**独立**声明源 |
| `ADR-CEP-00` 决策 1 | 本仓**不是**拓扑设计真源 ⇒ 本 change 只做「可跑 + 可复查」的交付示例，⛔ 不接管协议定义职责 |
| **本仓实测（2026-11-29 勘察）** | ① 生成器把 `params.ssp_id` 写到**每个**骨架模块；6 模块里 4 个是已准入类型 ⇒ `ParamValidationError` ⇒ `cpptlm_sim` rc=1（剥掉后 rc=0 / 300 cycles 正常）② `set_ssp_tables()` 全仓**无生产调用**；`params.ssp_id` 无人读 ③ 4 件套产出者今天是 Catch2 ④ `ssp_event_maps.json` 的 `maps` 为**空表** ⑤ `preregistration.json` 的 **H9 已存在且 13 项全 out_of_scope** |
| metis（2026-11-29 · 1 轮）| 15 条 gap ⇒ **6 条 P0** + 5 条 P1 + 4 条 P2 ⇒ **逐条处置见文末「metis 结论」段**（2 条**不采纳并写明理由**）|

## What Changes

**In Scope**:

- **T3.0** — ⭐ **生成器写面收窄**（实测缺陷的硬前置） — 模板新增可选键 `ssp_capable_modules`（**严格白名单**）；生成器**只**给这些模块写 `params.ssp_id` / `event_map_ref`，未声明 ⇒ **一处都不写**；provenance 拆「声明」与「事实」：`writes` 保留声明，新增 `applied`(bool) + `targets`(list)。新红因 `[GEN-07]`（非数组 / 元素非字符串 / 重名 / 不在骨架）+ `[GEN-08]`（模板未知键）。⚠️ 「目标模块类型是否真的吃 `ssp_id`」**不在**生成器里判（Python 无类型表 ⇒ 会成第二真源），改由 **G18 装配冒烟**（`cpptlm_sim <生成物> --cycles 0`）兜底
- **T3.1** — ⭐ **仿真器产 2 件**（4 件套的输入件） — 新增通用 `include/experiment/experiment_sink.hh`（sink 接口 + 注册表，**零 CEP 类型**）+ `include/tlm/cep/e2e_metrics.hh`（CEP collector：按**类型** `dynamic_cast` 聚合，⛔ 不按模块名猜）+ `src/main.cpp` 增 `--experiment-dir <dir>`
- **T3.2** — 洞检 CLI — `examples/cep_ssp_hole_check.cc`：**静态逐格**（`states × events`，每格独立解释）⇒ 洞命中数 / 检查格数；红因 `SSPE2E-01`（洞）/ `SSPE2E-02`（声明不可解析）/ `SSPE2E-03`（参数误用）
- **T3.3** — ⭐ **一条命令** `scripts/cep/ssp_e2e_run.sh` — 三模式：`--run`（生成 → 洞检 → 仿真 → 4 件套 → 断言）· `--verify-committed`（**零写盘**，只判入库产物）· `--reproduce`（scratch 重跑 + 字节比对）；前置检查 `h5py` + `build/bin/cpptlm_sim` + **仓根 CWD**
- **T3.4** — 声明面与生成物 — `configs/cep/user/mesh_cap_ssp.json`（**A 形态**：3 态 `none/read_cap/write_cap` × 3 事件 `Cap/Grow/Prune`，9 格**全定义**，`source: user_defined`）· `configs/cep_instances/e2e.json`（`family: user-defined` + `protocol_version: user:mesh_cap_ssp` + adapter）· `configs/cep_templates/ssp_e2e_mesh.template.json`（6 模块骨架 + 1 slot 指向 `w` / `home`）· 生成物 `configs/cep_ssp_e2e.json` + `.provenance.json`
- **T3.5** — 档位台账 — `test/cep_e2e_runs.jsonl` append 1 行（10 字段 + `metrics_13` + `metrics_sha256` 与入库文件一致 + `metrics_path` **被 git 跟踪**）+ `test/cep_e2e_run_tiers.json` 的 `run_tiers` 档 0 + `declaration_required`。⚠️ 证据目录必须是 `experimental/run-<date>-ssp-e2e/`（`.gitignore` 只放开 `run-*/{metrics.json,simulation_config.json}`）
- **T3.6** — 退役 / 降级 + 可抄走 — `[cep][ssp][emit]` 与 `scripts/test/cep_experiment_run.sh --ssp` 显式标 `harness-only`（可 grep）；`docs/guide/cep-ssp-e2e-demo.md`（模板 + 生成物 + **3 条命令** + 期望输出摘要 + h5py/build 前置 + 边界声明）

**Out of Scope**:

- ⛔ **运行期 SSP 消费**（用户 2026-11-29 裁决 Q3）：`set_ssp_tables()` **不接**进 `ModuleFactory`；6 模块骨架里 SSP 只在**生成期**起作用（slot 绑定 + provenance）
- ⛔ **协议语义 / 状态机正确性 / perm 投影正确性**（`ssp_interpreter` 既有职责；本 change 只判「声明面每格有定义」）
- ⛔ **时序 / hop / 消息级延迟**（属 S2 · `ADR-CEP-25`）
- ⛔ **转写内置协议的 `event_maps`**（`ssp_event_maps.json` 的 `maps` 保持空表；理由见「metis 结论」#1）
- ⛔ **新协议语义设计**（本 change 的 user SSP 是**能力转移**语义的最小 3 态机，⛔ 不是新协议提案；若需真实新协议 ⇒ 按 `ADR-CEP-20` 单向门去 ArchForge）
- ⛔ **拓扑级全绿宣称**（`docs/architecture/07-*.md` 的 SU 本次**不做**）
- ⛔ **台账与产物的 `_not_collected` 交叉校验闸**（改既有闸口径有回归风险 ⇒ 见 Impact「已知残留」）
- ⛔ **Catch2 装置产 4 件套的路径删除**（只**降级标注**，删除属独立变更）

## Capabilities

- **一条命令得到可复查的 E2E 证据**：`--run` 产出 4 件套 + 4 类断言；`--verify-committed` 让 CI 复查入库证据；`--reproduce` 让任何人从零重放并**字节比对**
- **「用户塞的协议」第一次走完闭环**：声明（`configs/cep/user/`）→ 装配 IAG（`[IAG-09]/[IAG-10]`）→ 仿真 → 计数 > 0；⛔ 但**不**等于协议语义被验证
- **生成器不再"写坏"拓扑**：写面按显式白名单收窄 + 装配冒烟 ⇒ 「生成 → 装配」这一步不再靠人工发现参数冲突
- **诚实的数据面**：13 必纳全 `not-collected` + 原因、`_measured` 恰 2 项、双向计数各自断言 ⇒ 「实测」与「未测量」在数据层可分

## Impact

| 面 | 影响 |
|---|---|
| **新增文件** | `include/experiment/experiment_sink.hh` · `include/tlm/cep/e2e_metrics.hh` · `examples/cep_ssp_hole_check.cc` · `scripts/cep/ssp_e2e_run.sh` · `configs/cep/user/mesh_cap_ssp.json` · `configs/cep_instances/e2e.json` · `configs/cep_templates/ssp_e2e_mesh.template.json` · `configs/cep_ssp_e2e.json`(+`.provenance.json`) · `docs/guide/cep-ssp-e2e-demo.md` · `experimental/run-2026-11-29-ssp-e2e/{metrics,simulation_config}.json` |
| **修改文件** | `tools/ssp_gen_topology.py` · `test/test_cep_ssp_gen_topology.sh` · `src/main.cpp` · `scripts/test/cep_experiment_run.sh`（`--ssp` 标 harness-only）· `test/test_cep_ssp_experiment_emit.cc`（用例名标 harness-only）· `test/cep_e2e_runs.jsonl` · `test/cep_e2e_run_tiers.json` · `scripts/CMakeLists.txt` · `examples/CMakeLists.txt` · `scripts/README.md` · `docs/ONBOARDING.md` · `docs/REPO-MAP.md` · `configs/cep_templates/minimal_ssp_soc.template.json`（补 `ssp_capable_modules`）· `configs/cep_ssp_soc_minimal.json`（重生成）|
| **冻结面** | **实现期零变动**（不碰 `experimental/preregistration.json` — 用现成 H9 的 13 项 out_of_scope · 不碰 `experimental/metrics.schema.json` · 不碰 `tools/render_report.py` · 不碰 `configs/cep/std/*` · 不碰 `docs/architecture/07-*.md`）；⚠️ **归档期 +1**：合并出的新 main spec `openspec/specs/cep-ssp-e2e-demo/spec.md` 命中 glob `openspec/specs/cep-*/spec.md` ⇒ **归档时必跑一次五步链**（Entry 声明行 → 产物 commit → `--update --authorized-by` → 清单**单独** commit → 无参复验 rc=0）|
| **既有实现** | 6 手写引擎 / `CohIfBundle` / `ssp_interpreter` / `ssp_loader` 的判据（E1~E16 · V-24-2 · `[IAG-09]/[IAG-10]`）**零行为变更**；`[cep][ssp][emit]` 只加标注，不改产出语义 |
| ⚠️ **档 0 的天花板** | 本 run 只证「拓扑级通路活性 + 声明面完整」；⛔ 不证协议语义、⛔ 不证时序、⛔ 不证兼容性 ⇒ 一切引用须带 `verification_scope` 的限定语 |
| ⚠️ **`protocol_path_msgs` 口径** | 单位 = **消息**（request 到达 + completion 回到）。闭环下约等于 **2 × 完成事务数** ⇒ ⛔ 不得与 `total_transactions` 互换、⛔ 不得由它推 `transactions_per_cycle` |
| ⚠️ **可复现的环境面** | `--reproduce` 必须**仓根 CWD**（`_norm_rel` 与 `protocol_instances` 都按 CWD 解析）；`h5py` / `build/bin/cpptlm_sim` 缺失时给可执行修复命令（⛔ 不静默跳过）|
| ⚠️ **`.gitignore` 只放开 2 件** | `trace.h5` / `report.html` 被忽略且 `git add` **不报错** ⇒ 「入库的 4 件套」实际是 2 件 + 运行期 2 件；文档须写明，⛔ 不得称「4 件套已入库」|
| **已知残留（本次不做，记录）** | ① 台账 `metrics_13_reasons` 与产物 `_not_collected` 的交叉校验闸（改既有闸口径有回归风险）② `adapter` 字段只判「非空」，未判「能解析到真实适配器」③ `SspDrivenProtocolEngine` 的运行期注入（属后续 change）|
| **表述纪律** | ✅ 可说「SSP **驱动的生成** + 拓扑级 E2E 一条命令」；⛔ 不得说「协议语义已验证 / 时序已建 / 支持任意协议 / 即插即用 / 本仓是拓扑设计真源 / 生成了插件代码 / 闭合了仿真回环」|

## Acceptance

- [ ] **生成器写面（关系式，⛔ 不是计数）**：`ssp_capable_modules` 声明 ⇒ **声明模块**有 `ssp_id` / `event_map_ref`，**非声明模块无该键**；未声明 ⇒ 产物中两键出现 **0** 次；provenance `applied == (声明非空)` 且 `targets == 声明集`
- [ ] **`[GEN-07]`**（非数组 / 重名 / 不在骨架）与 **`[GEN-08]`**（模板未知键，含拼错的 `ssp_capable_module`）**按签名**红（⛔ 不断言 rc≠0）
- [ ] **装配冒烟（G12b）**：`cpptlm_sim <生成物> --cycles 0` **rc=0**（无「未知参数」失败面）—— 这条取代「在 Python 里维护已准入类型表」
- [ ] **入库生成物未漂移**：`configs/cep_ssp_e2e.json` + `.provenance.json` 用 `--check` 判绿且**零写盘**（G13 式，纳入生成闸）
- [ ] **仿真器产 2 件**：`cpptlm_sim <topo> --cycles N --experiment-dir <dir>` 落 `simulation_config.json` + `metrics.json`，**Catch2 零参与**（可机判：证据目录里不含测试二进制痕迹；产出者由 main.cpp 路径决定）
- [ ] **13 必纳中 12 项 `not-collected` + 逐项原因**（`total_cycles` 是**实测支**：tick 数，⛔ 不得进 `_not_collected`）；`_measured` **恰** = `["total_cycles", "protocol_path_msgs"]`（⛔ 不得含其它键）
- [ ] **`protocol_path_msgs` 双向可判**：顶层附加键 = `requests_consumed + net_completions_in`（**消息级**，⛔ 非 `total_transactions`）；且 **两个方向各自 > 0** 都断言（防 `emit_completions:false` 下加总仍绿）；分向值落 `observation_keys.protocol_path_msgs_by_direction`
- [ ] **`total_transactions` / `transactions_per_cycle` 为 `not-collected`**（⛔ 不得写裸 0；`ADR-CEP-06` SU#1 §②）
- [ ] **档位声明 4 字段**：`simulation_mode: functional` · `verification_mode: sampled` · `verification_scope` 含「tick 数，**非**模型测得延迟」「零时序」「⛔ 不承诺语义」「运行期无 SSP 消费」· `hypothesis_id: H9`
- [ ] **预登记偏离显式化**：`simulation_config.json` 含 `preregistration_deviation: {key: "total_cycles", reason: ...}` ⇒ 明示 H9 把该键列为 out-of-scope 而本 run 实测它；`evidence_scope` 写「⛔ 不得据此宣称 H9 预注册结论」
- [ ] **洞检是全域判据**：`checked_cells == declared_cells == states × events > 0` 且 violations 空（A 形态 9 格全定义 ⇒ 任意序列都不命中洞）；**反向 fixture**：临时副本把一格改 `null` ⇒ **按签名** `SSPE2E-01` 非零退出
- [ ] **user-defined 实例四要素**：`family: user-defined` · `protocol_version: user:mesh_cap_ssp` · `adapter` 非空 · 该 SSP 已登记且 `source: user_defined`；装配 CLI 输出 **`[IAG] PASS — mounted=`**（⛔ 不得 `SKIP`、⛔ 不得只看 rc）
- [ ] **IAG 反向两条**（按签名）：`family` 与 `protocol_version` 分支不一致 ⇒ `[IAG-09]`；SSP 缺 `source: user_defined` ⇒ `[IAG-10]`
- [ ] **user SSP 不是既有协议的改名件**：其 `id` 不出现在 `configs/cep/std/`；且 `states×events` 维度与 mesif（5×6）/ tilelink（3×4）**均不同**；9 格全非空（E13 反例）
- [ ] **4 件套齐备**：`simulation_config.json` + `metrics.json`（仿真器）+ `trace.h5`（脚本补，attrs 标注 `grain=run-summary`）+ `report.html`（`render_report.py`）；`render_report.py <dir> --check` **rc=0**
- [ ] **一条命令**：`bash scripts/cep/ssp_e2e_run.sh --run` 从零跑完全链，**无手工步骤**；证据落 `experimental/run-2026-11-29-ssp-e2e/`
- [ ] **可复查 / 可重放**：`--verify-committed` **零写盘**只判入库产物；`--reproduce` 在 scratch 重跑并断言 `metrics.json` / `simulation_config.json` **字节相同**（幂等延伸到产物层）
- [ ] **台账三处一致**：`run_tiers` 档 0 + `declaration_required` + jsonl 行 10 字段齐 + `metrics_sha256` == 入库文件 sha256 + `metrics_path` **被 git 跟踪**（`cep_e2e_reconcile_check.sh` rc=0）
- [ ] **载体登记**：`scripts/README.md` 脚本表 + `docs/ONBOARDING.md §5.5` + ctest（`--verify-committed` 注册）+ `examples/cep_ssp_hole_check` 进 `examples/CMakeLists.txt` + `scripts/CMakeLists.txt` CEP config 清单（C6 对账 rc=0）+ `docs/REPO-MAP.md`
- [ ] **退役可 grep**：`[cep][ssp][emit]` 用例名与 `cep_experiment_run.sh --ssp` 输出含 `harness-only` 标记 ⇒ 「⛔ 不得以 Catch2 产 4 件套当必达-6 证据」有机器面
- [ ] **可抄走的 3 条命令**：`docs/guide/cep-ssp-e2e-demo.md` 明列 ① `./build.sh` ② `bash scripts/cep/ssp_e2e_run.sh --run` ③ `bash scripts/cep/ssp_e2e_run.sh --reproduce`，各带**期望输出摘要**与 h5py/build 前置
- [ ] **表述纪律零禁词**（可机判，只扫产物文件 · 排除禁令语境行）：⛔「即插即用」「支持任意协议」「协议语义已验证」「时序已建」「本仓是拓扑设计真源」「生成了插件代码」「闭合了仿真回环」
- [ ] **零回归**：`[cep]` 全绿 · `ctest` 全绿 · `scripts/test/cep_*.sh` 全绿（含 `cep_ssp_check.sh` / `cep_e2e_reconcile_check.sh` / `cep_iag_gate_reconcile_check.sh` / `cep_doc_ref_check.sh`）· `cep_freeze_check.sh` 无参 **rc=0** · `agents_md_lint.py --all --strict` rc=0 · `test_cep_ssp_gen_topology.sh` G1~G17 · `openspec validate --strict` valid

