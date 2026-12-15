# cep-ssp-l3-judgeability — design

## T5.0 前置勘察结论（决定 AC-2② 的入库形态）

**实测（scratch 跑 `configs/cep_ssp_l3_minimal.json` 300 cycles，⛔ 不写产物）**：

| 计数 | 值 |
|---|---|
| `ready()` | 1 |
| `violations()` | 0 |
| `flow_undeclared()` | 0 |
| `not_injected()` | 0 |
| `out_of_scope()` | 0 |
| `empty_sequence()` | 0 |
| `active_calls()` | `[0, 0, 0, 0, 0]`（零 dispatch） |

**决策树命中分支 ②（全 0）**：
- 11-30 重生成后是 **`judgeability == "judged"`**（participating 非空但零 dispatch ⇒ vacuous `judged`）；
- 依 AC-2④：`verification_scope` / 台账 `evidence_scope` 必须带「样本未触达」限定语；
- 持久面（`undecidable` ⇒ `ic3_reason` 含 `undecidable`）由**对账闸条件判据 + `--mutations` 反例**覆盖；
- `undecidable` 的真实端到端负控由 `ssp_l3_run.sh --negative-control` 的 scratch 两形态（洞命中 / flow 未声明）覆盖，⛔ 不入库。

## 关键设计（逐字照 improvement D-1~D-6，实施期不改口径）

- **D-1 产出方**：`cep_e2e` sink（run 级）+ `test_cep_ssp_experiment_emit.cc`（既有 SSP 产出方）。
- **D-2 participating 集**：`SspDrivenProtocolEngine` 中 `ready()==true` ∧ `ssp_id ∈ 桥声明的 user:<id>`；
  集空 ⇒ 四键一个都不写（无引擎 run 逐字不变）；`out_of_scope` / 未注入引擎不进参与集。
- **D-3 聚合**：
  - `ssp_violations` = Σ `violations()`；`ssp_judgeable` = AND `judgeable()`；
  - `judgeability = "undecidable"` iff `Σviolations > 0 ∨ Σflow_undeclared > 0`（参与集），否则 `"judged"`；
  - 多 distinct `ssp_id` ⇒ 不写 `ssp_id`（另三键照写）；单 distinct ⇒ 写该字符串；
  - `ssp_exit_classes` 为诊断字段（非 metric / 非 required / 不进 `_not_collected`）：`{not_injected, flow_undeclared, empty_sequence, out_of_scope}`（run 内全部 SSP 引擎 Σ）。
- **D-4 F10 只判可证伪蕴含**：`ssp_violations > 0 ⇒ ssp_judgeable == false`；
  `undecidable ∧ violations == 0` 不判红；有 `ssp_exit_classes` 时要求 `flow_undeclared > 0`。
- **D-5 scope 条件化**：`e2e_verification_scope(ticks, has_engine, zero_dispatch=false)`；`has_engine=false` 分支逐字保持旧文本。
- **D-6 三处工具同组**：`render_report.py` / `run_sweep.py` / `ab_compare.py` 使用同一组 F8/F9/F10/F11 判据；F4 短路同批除净。

## 真实负控的 scratch 形态（T5.5 / AC-15）

- 接线：在 L3 最小载体基础上把 `w.1` 接到 `ssp0.0`（引擎真实收到 request 回调；原载体 `ssp0` 零 dispatch）。
- **flow 未声明**：scratch event_map 删掉 `request` 条目（loader 允许，因私有事件为空）；引擎收 request ⇒ `flow_undeclared > 0`、`violations == 0`、`ssp_judgeable == true`、`judgeability == "undecidable"`。
- **洞命中**：scratch 声明面把 `transition[0][0]` 置 `null`（loader 允许单格空洞，E13 仅在**全为空**时拒）；引擎收 `request.read` ⇒ `violations > 0`、`ssp_judgeable == false`、`judgeability == "undecidable"`。
- 全程 scratch · 零写盘；⛔ 不写 `experimental/`。

## 冻结面（7 件）与五步链

- 实施期：`experimental/metrics.schema.json` + `tools/{render_report,run_sweep,ab_compare}.py`（commit #1）；
- 归档期：`openspec/specs/{cep-ssp-runtime,cep-core-contracts,cep-ssp-e2e-demo}/spec.md`（commit #2）；
- 授权 Entry = 台账 Entry #578 预登记范围；`--update` 两次、清单各自单独 commit。
