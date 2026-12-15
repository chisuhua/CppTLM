# cep-ssp-l3-judgeability: 实施计划（TDD 5 步 · P1）

> **配套**：`.rddf/improvements/cep-ssp-l3-judgeability.md`（✅ 2026-12-15 user 批准 · 27 AC）
> **决策真源**：`ADR-CEP-06` SU#13（台账 Entry #573）· `ADR-CEP-24` SU#9（Entry #575）· objective `obj-cep-ssp-driven-pipeline` §4.5（SYN-4 的 S2）
> **生成时间**：2026-12-15 · **生成方式**：`rdd-builder` P0 approve（`phase0_approval.sh`，auto-pick case 1）+ 本文件手写（`phase1_plan.sh` 的 writing-plans 委托不可用）
> **分支 / 执行模式**：待 P1.5 `phase1_5_deps.sh` 判定（10 task + 跨 `include/`/`tools/`/`scripts/`/`specs/` ⇒ 预期 **worktree**）

---

## Goal

把「SSP 生产 run 的**语义可判性**」从引擎侧接到**产物层与判定面**：`metrics.json` 写 run 级 `judgeability`（恰两值）+ 三个判别子；三处判据输出面能机判 ⚪（`undecidable`）；F4 形态缺陷同批修；随后刷新入库证据并闭合 S1 遗留的对账 orphan。

**DoD**：27 条 AC 全绿 + `cep_e2e_reconcile_check` rc=0（含 `--mutations`）+ 7 件冻结面走完「1 个授权 Entry + 2 次 `--update`（各自 commit）」。

---

## 关键约束（实施期不得自行改口径）

| 约束 | 来源 | 含义 |
|---|---|---|
| **写键条件 = participating 引擎非空** | SU#9 V-24-19 ③ + metis #1 | 权威条件 = 引擎 ready 且 `ssp_id ∈ 桥声明的 user:<id>`；⛔ 不用 sink 谓词、⛔ `out_of_scope`/未注入不算 |
| **`verification_scope` 条件化，不全局改写** | metis #2 | 无引擎 run 的文本**逐字不变**（否则 `cep_ssp_e2e_check.sh:94` 与 SINK-4 假红） |
| **单向蕴含** | SU#13 | 只允许 `ssp_judgeable == false ⇒ judgeability == "undecidable"`；⛔ 不得用 `true` 反推 `judged` |
| **`judgeability` 进 properties 不进 required** | SU#13 + `ADR-CEP-06:1150` | schema 里 `enum` 恰两值 |
| **⛔ `judgeability` 不进 `_not_collected`** | SU#13 | 它不是「未采集」，是语义判定 |
| **三态优先级不变** | SU#13 | `violation > not-applicable > pass`；`undecidable` 只是 ⚪ 的新触发条件 |
| **五步链 = 1 Entry + 2 次 `--update`** | metis #6 | 实施期后一次 + 归档期（spec 合并）后一次；**清单各自单独 commit**，⛔ 与台账合并提交 |
| **T5.0 的结论钉死 AC-2② 形态** | improvement T5.0 | 勘察结果写 `design.md`，⛔ 实施期不得改口径 |

---

## TDD 5 步

### Step 1 · 先立判据（红）

- `scripts/test/cep_ic3_report_states_check.sh`：F1~F4 保留，新增 **F5~F11**（三处工具各一条；badge 正则放宽为 `<div class="(bad|ok|warn)"[^>]*>`；新增 **schema 解析式 fixture**：`judgeability` 在 `properties` / `enum` 恰两值 / ⛔ 不在 `required`）。
- `test/` 侧：`judgeability` 四键的写入/缺失形态（AC-1/AC-2/AC-3），以及单向蕴含的负控。
- `scripts/cep/ssp_l3_run.sh` 的 `assert_l3`：翻转 `:106-107` / `:114` / `:12` 的**反向陈述**（原「⛔ 无 judgeability」⇒「必须写且四键一致」）。

### Step 2 · 实现（引擎 → sink → schema → 三工具）

| 序 | Task | 落点 |
|---|---|---|
| 1 | **T5.0 勘察**（决定 AC-2② 形态） | scratch 跑 L3 载体，读 `violations()` / `flow_undeclared()` / `not_injected()` / `empty_sequence()`；结论写 `design.md` |
| 2 | **T5.1** `judgeable` 比特搬运 | `include/tlm/cep/ssp_driven_protocol_engine.hh`：`dispatch()` 内 `judgeable_ &= r.judgeable` + `bool judgeable() const`（⛔ 不改计数语义 / `set_ssp_tables` 签名） |
| 3 | **T5.2** sink 写四键 + scope 条件化 | `include/tlm/cep/e2e_metrics.hh`：participating 集合判据 → 写四键；`e2e_verification_scope(bool)`；`absent` 与无引擎分支**零字节漂移** |
| 4 | **T5.3** schema 值域（冻结面①） | `experimental/metrics.schema.json` |
| 5 | **T5.4** 三处判据输出面同批（冻结面②③④） | `tools/render_report.py` / `run_sweep.py` / `ab_compare.py`：三态读取 + `data-reason` + **F4 短路同批修** + ⛔ 无「通过」字样 |
| 6 | **T5.5** fixture 与一条命令 | `scripts/test/cep_ic3_report_states_check.sh`（F5~F11）+ `scripts/cep/ssp_l3_run.sh`（翻转 + scratch 负控，⛔ 零写盘） |
| 7 | **T5.6** 入库证据刷新 + orphan 闭合 | `experimental/run-2026-11-30-ssp-l3/` 两件（`--out /tmp/...` 再替换，避 `SSPL3-04`）+ `test/cep_e2e_runs.jsonl` + `test/cep_e2e_run_tiers.json` + `test/test_cep_ssp_experiment_emit.cc` + `cep_e2e_reconcile_check.sh` 条件判据与 `--mutations` ⇒ **rc=0** |
| 8 | **T5.7** spec 三增量 | **已由 P0 生成并 `openspec validate --strict` 通过**（见下「P0 产物与事实订正」） |
| 9 | **T5.8** 反向陈述清扫 + 归因登记 + 文档同步 | `ssp_l3_run.sh`(`:12`/`:106-107`/`:114`/`:188`) · `docs/guide/cep-ssp-e2e-demo.md`(`:143`/`:159`) · `e2e_metrics.hh`(`:15`/`:56`) · ⛔ 不改 `cep_ssp_e2e_check.sh:94` 与 SINK-4 · `test/cep_adr_structural_deferrals.json` 登记 · `include/tlm/cep/AGENTS.md` / `scripts/README.md` / `docs/REPO-MAP.md` |
| 10 | **T5.9** 五步链 + 收口 | 授权 Entry（#578 预登记范围）→ 实施期产物 commit → `cep_freeze_check.sh --update --authorized-by` → 清单单独 commit → 归档期 spec 合并后用一次 `--update` → 清单单独 commit；两次无参复验 rc=0；另加 **spec↔实现一致性闸** |

### Step 3 · 回归

- `[cep]` 全组 + `[pcie]`/`[tlm_unit]` 不退化；`scripts/test/cep_*.sh` 全套 rc=0（逐闸看 `[SKIP]` / `[DEGRADED]` 不计入绿）。
- ⛔ 冻结面校验：实施期与归档期**各一次**无参 `cep_freeze_check.sh` rc=0。

### Step 4 · 变异（判据有牙）

- 每条新判据至少一处决定性变异（例：把 `judgeability` 写成 `judged` 恒值 ⇒ ⚪ 面必红；删 `data-reason` ⇒ F6 必红；把 `undecidable` 塞进 `_not_collected` ⇒ F9 必红）。
- 逐条「破坏 ⇒ 必红 ⇒ 还原 ⇒ 复绿」，红因须**语义正确**。

### Step 5 · 收口核对（AC ↔ 证据）

27 条 AC 逐条落证据（本计划不复制 AC 文本，真源 = improvement 的 `## Acceptance`）；verifier 另出 `.rddf/reviews/cep-ssp-l3-judgeability-verify.md`。

---

## P0 产物与事实订正（实施期须沿用）

1. **生成器的多 capability 限制**：improvement 的 `**delta**: added A · modified B · modified C` 被 `generate_full_proposal.py` 当成**单个** capability 名 ⇒ 生成出非法目录 `specs/cep-ssp-runtime · modified cep-core-contracts · modified cep-ssp-e2e-demo/`。已删除，改为**手写三件**（主 spec 逐字抽取 + 定点插入，场景名守恒：`cep-core-contracts` 3 个 / `cep-ssp-e2e-demo` 2 个）。⇒ **rdd-workflow 侧应报改进项**（`**delta**` 多 capability 支持）。
2. **improvement 的 requirement 名有误**：其 `**语义要求**` 写 `cep-ssp-e2e-pipeline`，但主 spec 里该 capability 的 requirement 名 = **`cep-ssp-e2e-demo`**（「能力边界不被越读」是它的**场景**名）。delta 按**实测名**落地；AC-24/文档同步时须沿用实测名。
3. **`phase1_plan.sh` 的 writing-plans 委托不可用**（`skill_use` 不存在于 bash）⇒ 本计划由 agent 手写（per 工件归属规则：`design.md` 与 plan 由执行 change 的 agent 负责）。
