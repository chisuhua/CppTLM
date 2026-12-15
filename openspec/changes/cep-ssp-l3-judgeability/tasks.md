## Tasks

> 生成方式：`rdd-builder` P1 手工补齐（`phase1_plan.sh` 只建骨架；任务真源 = `.rddf/plans/cep-ssp-l3-judgeability.md` 的 T5.0–T5.9）
> 顺序：T5.0 → T5.1 → T5.2 → T5.3 → T5.4 → T5.5 → T5.6 → T5.7 → T5.8 → T5.9

- [x] **T5.0 前置勘察**：scratch 跑 L3 载体（⛔ 不写产物），读 `violations()` / `flow_undeclared()` / `not_injected()` / `empty_sequence()`；按决策树钉死 AC-2② 的形态，结论写 `design.md`
- [x] **T5.1** `include/tlm/cep/ssp_driven_protocol_engine.hh`：`dispatch()` 内搬运 `judgeable` + 暴露 `bool judgeable() const`（⛔ 不改计数语义 / `set_ssp_tables` 签名）
- [x] **T5.2** `include/tlm/cep/e2e_metrics.hh`：participating 集合判据 → 写 `ssp_id` / `ssp_violations` / `ssp_judgeable` / `judgeability` + `e2e_verification_scope(bool)` 条件化（⛔ `absent` 与无引擎分支零字节漂移）
- [x] **T5.3** `experimental/metrics.schema.json`：加 `judgeability`（`enum` 两值 · ⛔ 不进 `required` · ⛔ 不动 13 必纳）**（冻结面）**
- [x] **T5.4** `tools/render_report.py` + `run_sweep.py` + `ab_compare.py`：三态读取 + `data-reason`/`data-reasons` + **F4 短路同批修** + ⛔ `undecidable` 下不得渲染「通过」**（冻结面 · 3 件）**
- [x] **T5.5** `scripts/test/cep_ic3_report_states_check.sh`（F5~F11 + schema 解析式 fixture）+ `scripts/cep/ssp_l3_run.sh`（翻转 `assert_l3` 反向陈述 + scratch 负控，⛔ 零写盘）
- [x] **T5.6** 入库证据刷新 + orphan 闭合：`experimental/run-2026-11-30-ssp-l3/` 两件（`--out /tmp/...` 再替换）· `test/cep_e2e_runs.jsonl` 补条目 · `test/cep_e2e_run_tiers.json` 登记档 0 · `test/test_cep_ssp_experiment_emit.cc` 补写 · `cep_e2e_reconcile_check.sh` 条件判据 + `--mutations` ⇒ **rc=0**
- [x] **T5.7** spec 三增量（`cep-ssp-runtime` ADDED + `cep-core-contracts` / `cep-ssp-e2e-demo` MODIFIED；⚠️ 实测 requirement 名为 `cep-ssp-e2e-demo`，非 improvement 写的 `cep-ssp-e2e-pipeline`）**（P0 已生成，`openspec validate --strict` = valid）**
- [x] **T5.8** S1 反向陈述清扫（`ssp_l3_run.sh` `:12`/`:106-107`/`:114`/`:188` · `docs/guide/cep-ssp-e2e-demo.md` `:143`/`:159` · `e2e_metrics.hh` `:15`/`:56`）+ 归因登记 `test/cep_adr_structural_deferrals.json` + 文档同步（`include/tlm/cep/AGENTS.md` / `scripts/README.md` / `docs/REPO-MAP.md`；⛔ 不改 `cep_ssp_e2e_check.sh:94` 与 SINK-4）
- [x] **T5.9** 五步链 + 收口（实施期 --update + 清单 commit + 一致性闸已完成；归档期 spec 合并后第二次 --update 待归档阶段执行）：授权 Entry → 实施期产物 commit → `cep_freeze_check.sh --update --authorized-by` → 清单单独 commit →（归档期 spec 合并后）再 `--update` → 清单单独 commit；两次无参复验 rc=0；新增 spec↔实现一致性闸
