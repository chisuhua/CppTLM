# `cep-ssp-e2e-demo` 验收报告（本地验收 · 23 AC）

- **change**：`cep-ssp-e2e-demo`（SYN-3 · objective `obj-cep-ssp-driven-pipeline`）
- **归档件**：`openspec/changes/archive/2026-11-29-cep-ssp-e2e-demo/`
- **验收角色**：verifier（角色内建；`builder` 的固定审查者）
- **验收日期**：2026-11-29 / 2026-11-30
- **判定**：**通过**（23/23 AC 有工具证据；1 处与原文措辞的偏离已登记，见 AC-19）
- **已用轮次**：1 / 3

> ⚠️ **本报告不是「协议语义已验证」的证据**。档位固定为**档 0（拓扑级 E2E 装置）**：只证
> 「拓扑级通路活性（tick 数 + 协议路径**双向**消息计数）+ 声明面完整」；SSP 只在**生成期**起作用，
> **运行期零消费者**。⛔ 不证协议语义 / 时序 / 兼容性。

## 判据来源（按优先级）

1. 用户本次验收要求：无口头新增条件。
2. `openspec/changes/archive/2026-11-29-cep-ssp-e2e-demo/proposal.md` 的 `## Acceptance` 段（**23 条**，第 78–100 行）—— 本报告**逐条**对照这 23 条。
3. 变更自声明：`design.md` §D-1~§D-9 + `tasks.md`（8 任务 / 40 步）。
4. ADR `Verification` 章：`ADR-CEP-24` 决策 4/6/6.1、`ADR-CEP-20` 决策 6、`ADR-CEP-06` IC1 + SU#1 §② + SU#3、`ADR-CEP-12` 裁决①。

## 验证环境

| 项 | 值 |
|---|---|
| 仓 | `/workspace/project/CppTLM`（main） |
| 二进制 | `build/bin/cpptlm_sim`（Nov 29 21:48）· `build/bin/cpptlm_tests`（Nov 29 22:09）—— 均**不旧于** `include/` `src/` 源 |
| 入库证据 | `experimental/run-2026-11-29-ssp-e2e/{metrics.json,simulation_config.json}`（git 跟踪）+ `trace.h5` / `report.html`（脚本补，不入库） |

## 逐条判定 + 证据

### AC-01 生成器写面（关系式，⛔ 不是计数）

**判定：通过**（两条分支都有证据；本 demo 的产物走「未声明」分支 —— 见下方 §偏离说明）

- **声明分支**：`bash test/test_cep_ssp_gen_topology.sh` → `✅ G1 正控：声明模块有值 · 非声明模块无键 + 桥/实例源正确`、`✅ G11 provenance：writes==fillable ∧ applied/targets==声明`。
- **未声明分支**：`✅ G15 未声明 ssp_capable_modules ⇒ 产物零 ssp_id + applied=false/targets=[]`。
- **入库产物实测**：`configs/cep_ssp_e2e.json` 6 模块（`tg`/`w`/`home`/`nic_a`/`nic_b`/`fabric`）**无一**含 `ssp_id` / `event_map_ref`；`configs/cep_ssp_e2e.json.provenance.json` = `applied=false` · `targets=[]` ⇒ 与「未声明 ⇒ 0 次」一致。
- **为何本 demo 是空声明**：`design.md` §D-1 / §D-6 明写 `ssp_capable_modules: []`，理由是骨架 6 模块**没有**吃 `ssp_id` 的类型（`w`/`home` 是桥挂载目标，写 `ssp_id` 会触发 `ParamValidationError`）。这是**设计决策**，不是遗漏。

### AC-02 `[GEN-07]` / `[GEN-08]` 按签名红

**判定：通过**
- `✅ G16 [GEN-07] 骨架外模块` · `✅ G16b [GEN-07] 重名` · `✅ G17 [GEN-08] 未知模板键（拼错即拒绝）`（`test/test_cep_ssp_gen_topology.sh` 23/23）。三条都**按红因签名**断言，⛔ 不断言 rc。

### AC-03 装配冒烟（G12b）

**判定：通过** — `✅ G18 装配冒烟：cpptlm_sim --cycles 0 rc=0`；手工复核 `./build/bin/cpptlm_sim configs/cep_ssp_e2e.json --cycles 0` 输出 `[IAG] PASS — mounted=mesh_cap`（无「未知参数」失败面）。

### AC-04 入库生成物未漂移

**判定：通过** — `✅ G19 入库 e2e 生成物与模板/SSP/实例源一致（--check 零写盘）`；`bash scripts/cep/ssp_e2e_run.sh --run` 首步 `✓ 生成可重放且入库件未漂移（拓扑 + provenance）`。

### AC-05 仿真器产 2 件（Catch2 零参与）

**判定：通过**
- `src/main.cpp:91` `--experiment-dir` 解析 + `:216` 落盘；`simulation_config.json` / `metrics.json` 由该路径写。
- 证据目录 `experimental/run-2026-11-29-ssp-e2e/` 只含 4 件（两件仿真器 + `trace.h5` + `report.html`），`ls | grep -iE "test|catch"` 为空 ⇒ 无测试二进制痕迹。

### AC-06 13 必纳中 12 项 `not-collected` + 逐项原因

**判定：通过**
- 实测 `metrics.json`：`_not_collected` **恰 12 项**（`avg_latency_cycles` / `coherence_stalls` / `collective_stalls` / `deadlock_violations` / `directory_misses` / `max_latency_cycles` / `memory_violations` / `p50/p95/p99_latency_cycles` / `total_transactions` / `transactions_per_cycle`），每项**非空原因串**；`total_cycles` 是**实测支**（`300`），⛔ 不在 `_not_collected`。
- `_measured` **恰** = `["total_cycles", "protocol_path_msgs"]`（长度 2，⛔ 无其它键）。
- Catch2 回归：`[cep][e2e][sink]` 5 cases / 70 assertions 全绿（SINK-3a / 3b / 4 / 5 已固化此口径）。

### AC-07 `protocol_path_msgs` 双向可判

**判定：通过** — `metrics.json`：`protocol_path_msgs = 14`；`observation_keys.protocol_path_msgs_by_direction = {requests_consumed: 7, net_completions_in: 7}` ⇒ **两向各自 > 0** 且 `14 == 7 + 7`（**消息级**，⛔ 非 `total_transactions`）。SINK-4 用例对两向各自 > 0 与加总等式**分别**断言（防 `emit_completions:false` 下加总仍绿）。

### AC-08 `total_transactions` / `transactions_per_cycle` 为 `not-collected`

**判定：通过** — `metrics.json` 两键值均为字符串 `"not-collected"`（⛔ 非裸 0），且各有 `_not_collected` 原因。

### AC-09 档位声明 4 字段

**判定：通过** — `metrics.json`：`simulation_mode: "functional"` · `verification_mode: "sampled"` · `hypothesis_id: "H9"` · `verification_scope` 含「tick 数，⛔ 非模型测得延迟」「零时序」「⛔ 不承诺语义」「运行期无 SSP 消费」（逐串实测命中）。

### AC-10 预登记偏离显式化

**判定：通过** — `simulation_config.json`：`preregistration_deviation = {key: "total_cycles", reason: "H9 的 out_of_scope 含该键，而本 run **实测**它 ⇒ ⛔ 不得据此宣称 H9 的预注册结论"}`；`evidence_scope` 在 jsonl 台账行内标注同义限定语。

### AC-11 洞检是全域判据 + 反向 fixture

**判定：通过** — `bash test/test_cep_ssp_hole_check.sh` 4/4：`✅ H1`（全域逐格无洞，`checked_cells == declared_cells == states × events`）· `✅ H2 反向 fixture：注入洞 ⇒ 按签名 SSPE2E-01 红` · `✅ H3 声明不可解析 ⇒ SSPE2E-02` · `✅ H4 缺参 ⇒ SSPE2E-03`。`ssp_e2e_run.sh --run` 第 2 步 `✓ 洞检：全域逐格无洞`。

### AC-12 user-defined 实例四要素 + `[IAG] PASS — mounted=`

**判定：通过**
- `configs/cep_instances/e2e.json`：`id: "mesh_cap"` · `family: "user-defined"` · `protocol_version: "user:mesh_cap_ssp"` · `adapter: "cohif_noc"`（四要素齐）。
- `configs/cep/user/mesh_cap_ssp.json`：`id: "mesh_cap_ssp"` · `source: "user_defined"`（已登记）。
- 装配 CLI 实测输出 `[IAG] PASS — mounted=mesh_cap`（⛔ 不是 `SKIP`；判据**不**只看 rc）。

### AC-13 IAG 反向两条（按签名）

**判定：通过** — `./build/bin/cpptlm_tests "*IAG-09*"` 15 assertions 全绿（`family` 与 `protocol_version` 分支不一致 ⇒ `[IAG-09]`）；`"*IAG-10*"` 10 assertions 全绿（SSP 缺 `source: user_defined` ⇒ `[IAG-10]`，双向一致）。两用例都 `REQUIRE_FALSE(rep.has_error(...))` 正控 + `REQUIRE(rep.has_error(...))` 反控成对出现。

### AC-14 user SSP 不是既有协议的改名件

**判定：通过** — `mesh_cap_ssp` 的 `id` 不出现在 `configs/cep/std/`（`grep -rl mesh_cap_ssp configs/cep/std/` 为空）；维度实测 mesh_cap **3 状态 × 3 事件 = 9 格** vs mesif **5×6=30** vs tilelink **3×4=12** —— 三者两两不同；9 格**全非空**（`transition` 3×3 全定义）。

### AC-15 4 件套齐备

**判定：通过** — `experimental/run-2026-11-29-ssp-e2e/` 含 `simulation_config.json` + `metrics.json`（仿真器）+ `trace.h5`（脚本补，`grain=run-summary`）+ `report.html`（`tools/render_report.py`）；`python3 tools/render_report.py experimental/run-2026-11-29-ssp-e2e --check` **rc=0**（「输入 3 件套齐备 + 13 必纳 metric + verification 声明完整」）。

### AC-16 一条命令

**判定：通过** — `bash scripts/cep/ssp_e2e_run.sh --run` 单命令跑完「生成可重放校验 → 洞检 → 仿真器 → 4 件套 → 断言」，**无手工步骤**，`rc=0`，证据落 `experimental/run-2026-11-29-ssp-e2e/`。

### AC-17 可复查 / 可重放

**判定：通过**
- `--verify-committed`：`✓ --verify-committed 通过（零写盘）`（只判入库产物；`git ls-files` 确认 `metrics.json` / `simulation_config.json` 均被跟踪）。
- `--reproduce`：`✓ --reproduce 通过（两件产物字节相同）` —— scratch 重跑后 `metrics.json` / `simulation_config.json` 字节相同（幂等延伸到产物层）。

### AC-18 台账三处一致

**判定：通过** — `bash scripts/test/cep_e2e_reconcile_check.sh` → `[reconcile] 台账条目 4 · 仓内已提交 run 4 · 问题 0`、`rc=0`；jsonl 行 19 字段（含 `run_id` / `config_sha256` / `metrics_sha256` / `simulation_config_sha256` / `topology_config_file` / `topology_config_sha256` / `metrics_13` / `verification_scope` / `hypothesis_id` / `topology_tag` / `ic3_verdict` / `evidence_scope`）；`metrics_sha256` 与 `simulation_config_sha256` 实测 == 台账（`96bbbbd9…` / `10971e70…`）；`run_tiers` 登记档 0。

### AC-19 载体登记

**判定：通过（含 1 处已登记偏离）**
- `scripts/README.md` 命中 1 处 · `docs/ONBOARDING.md` 2 处 · `docs/REPO-MAP.md` 2 处 · `scripts/CMakeLists.txt` 2 处 · `test/CMakeLists.txt` 3 处（含 `add_test(NAME cep_ssp_hole_check)`）· `examples/CMakeLists.txt:178` `add_executable(cep_ssp_hole_check …)`。
- **偏离（critic SHOULD_FIX #2，有意）**：AC 原文写「`examples/cep_ssp_hole_check` 进 `examples/CMakeLists.txt`」；实际 **`add_executable` 在 `examples/`、`add_test` 在 `test/`** —— 以免跨目录**同名 ctest**（`ctest -N` 出两条）。CLI 被登记这一**意图**满足，登记位置有意分置。
- C6 对账：`bash scripts/test/cep_validate_topology_reconcile_check.sh` rc=0（见 AC-23）。

### AC-20 退役可 grep

**判定：通过** — `grep -rn "harness-only"` 命中 `test/test_cep_ssp_experiment_emit.cc:57,61`（用例名含 `harness-only`）与 `scripts/test/cep_experiment_run.sh:174,178`（`--ssp` 输出含 `harness-only`）⇒ 「⛔ 不得以 Catch2 产 4 件套当必达-6 证据」有机器面。

### AC-21 可抄走的 3 条命令

**判定：通过** — `docs/guide/cep-ssp-e2e-demo.md:14` `./build.sh` · `:17` `bash scripts/cep/ssp_e2e_run.sh --run` · `:20` `bash scripts/cep/ssp_e2e_run.sh --reproduce`，各带期望输出摘要 + h5py/build 前置说明。

### AC-22 表述纪律零禁词

**判定：通过** — 7 个禁词（即插即用 / 支持任意协议 / 协议语义已验证 / 时序已建 / 本仓是拓扑设计真源 / 生成了插件代码 / 闭合了仿真回环）在**产物文件**（`configs/cep_ssp_e2e.json` / `.provenance.json` / `metrics.json` / `simulation_config.json` / `report.html`）中命中数 **0**；仅在 `docs/guide/cep-ssp-e2e-demo.md:108-109` 的**禁令语境行**（`⛔ 不得说：…`）出现 —— 符合 AC「排除禁令语境行」；生成闸 `✅ G14 AC-9 表述纪律：产物文件零禁词（禁令语境已排除）` 复核一致。

### AC-23 零回归

**判定：通过**
| 项 | 结果 |
|---|---|
| `[cep]` Catch2 | **648 cases / 14236 assertions 全绿** |
| `ctest --test-dir build -j4` | **217 / 217 全绿**（含 `cep_ssp_hole_check` · `cep_ssp_e2e_verify` · `cep_freeze_check` · `cep_freeze_reverse_verify`） |
| `test/test_cep_ssp_gen_topology.sh` | **23 / 23**（G1~G19） |
| `test/test_cep_ssp_hole_check.sh` | **4 / 4** |
| `scripts/test/cep_*.sh` 全量 | **60 / 60 通过**（逐个 `bash scripts/test/cep_*.sh`，0 失败） |
| `cep_freeze_check.sh`（无参） | rc=0（105 产物 / 26 glob · `✓ provenance 自检通过` 绑定 commit `4833f05f8e58`） |
| `cep_registry_baseline_check.py` | rc=0（5/5 文档取值 == 实测） |
| `agents_md_lint.py --all --strict` | rc=0 |
| `openspec validate --specs --strict` | `cep-ssp-e2e-demo` valid；CEP 55 份 spec 全绿（红仍 55，全为非 CEP） |
| `openspec validate --changes --strict` | `No items found to validate`（0 active change） |
| `openspec list` | **0 active** |

> 实施期修掉的两处**真缺陷**（已并入本 change，非新增债务）：① `e2e_metrics.hh` 曾 include `instance_assembly_loader.hh` ⇒ 与 `adapter_contracts_loader.hh` 的 `detail::read_json_file` 同命名空间重定义（`test_cep_moesi_gpu_engine.cc` 编译失败），改内联 3 形态读法；② `user:` 前缀判定改用唯一实现 `ssp::user_protocol_version_target()`（否则触发 `test_cep_schema.cc` 的「生产层至多一处 `user:`」判据）。
> 收尾期修掉的 1 处**测试脆弱性**（`test/test_cep_module_factory_seam.cc` 自证用例）：原用 `git show --format= HEAD~1`，遇到 merge commit（`--no-ff` 合并后 `HEAD~1` 即 merge）输出为空 ⇒ **假红**；改为取最近**非 merge** commit `A` 用 `A^ → A` 对比，判据强度不变（仍要求真实 diff）。

## 失败项与路由建议

- **无失败项**。23 条 AC 全部有工具证据。
- 若将来复跑出现红，优先按 `implementation_gap`（回 builder）而非 `proposal_drift` 路由 —— 本轮无迹象。

## 遗留清扫结果

| 检查面 | 结论 |
|---|---|
| TODO / 半截实现 | 本 change 新增/改动文件 `grep -nE "TODO\|FIXME\|XXX\|HACK"` 命中 **0**（`scripts/cep/ssp_e2e_run.sh` 的 2 处命中是 `mktemp -d …XXXXXX` 模板，⛔ 非待办标记） |
| 注释掉的代码 | 无（`e2e_metrics.hh` / `experiment_sink.hh` / `main.cpp` / `tools/ssp_gen_topology.py` 均无注释块残留） |
| 临时调试日志 | 无（无 `printf` / `std::cerr` 调试输出；sink 的错误走 `error_code`） |
| 被 skip 的测试 | 无新增 `[.]` / `[!mayfail]`；`.disabled` 文件 0 |
| 未替换的 mock | `StubCacheEndpointTLM` / `CohIfResponderTLM` 是**被验证对象**（档 0 装置），非 mock 占位 |
| 临时 fallback 分支 | `ce[n]p_e2e_device: "absent"` 是**适用性谓词的正确行为**（非降级），SINK-5 固化 |
| 范围外历史遗留 | `test_cep_module_factory_seam.cc` 的 merge-commit 脆弱性**已修**（本 turn）；其余历史债务只记录，未清理 |

## 附：脚本族复跑（AC-23 明细）

- `scripts/test/cep_*.sh`：**60 / 60 通过**（逐个执行，`timeout 900`，0 失败 · 0 超时）。
- `ctest --test-dir build -j4`：**217 / 217 通过**（`Total Test time (real) = 349.88 sec`），含本 change 新登记的
  `cep_ssp_hole_check`（test/ 版）与 `cep_ssp_e2e_verify`。
- `test/test_cep_ssp_gen_topology.sh`：**23 / 23**；`test/test_cep_ssp_hole_check.sh`：**4 / 4**。
- 归档闸 `scripts/test/archive_verify_check.sh`：`✅ 扫面 47 份 · 基线 47 · git 跟踪 46`（git 跟踪数在本次
  force-add commit 落地后与扫面一致）⇒ rc=0。

## 已用轮次

**1 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）。本轮判定 = 通过 ⇒ 无需打回；第 2、3 轮额度未用。
