---
name: cep-ssp-l3-judgeability
priority: P1
phase: phase-10
category: core-impl
type: feature
主题: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
依赖: ADR-CEP-06, ADR-CEP-24, ADR-CEP-20, ADR-CEP-12, cep-ssp-l3-wiring
来源: objective obj-cep-ssp-driven-pipeline §4.5（SYN-4 的 **S2**）· S1 `cep-ssp-l3-wiring` 已归档（台账 Entry #577）· 架构裁决 Entry #573（`ADR-CEP-06` SU#13）+ #575（`ADR-CEP-24` SU#9）· metis 1 轮（24 条处置见文末）
生成时间: 2026-12-01
状态: "✅ **已归档**（2026-12-15 · change `cep-ssp-l3-judgeability` → `openspec/changes/archive/2026-12-15-cep-ssp-l3-judgeability/` · 台账 Entry #578（立项/授权）→ #583（归档 + 五步链 7 件 hash 变更 = 实施期 4 + 归档期 3）· 验收 `.rddf/reviews/cep-ssp-l3-judgeability-verify.md` 26 pass / 1 partial / 0 fail（AC-24 归档期第二次 --update 已由 Entry #583 闭合）· 状态行 2026-12-15 回填）"
roadmap_ref:
  project_id: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
  phase: phase-10
---

# cep-ssp-l3-judgeability

**主题**: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
**优先级**: P1 | **来源**: objective `obj-cep-ssp-driven-pipeline` §4.5（SYN-4 的 **S2**）· S1 已归档（Entry #577）
**阶段**: phase-10 | **分类**: core-impl | **类型**: feature

> **spec-delta 声明**（per D3 契约）：本 change **同批**改三个 capability ——
> ① `cep-ssp-runtime` **新增** requirement（判定面上抛）⇒ `added`；
> ② `cep-core-contracts` 的既有 requirement `cep-experiment-output-contract` 的 **IC3 场景**增补「`judgeability == "undecidable"` ⇒ 不适用」分支 ⇒ `modified`（依据 = `ADR-CEP-06` SU#13 §①3 / §⑧「主 spec 同批对齐 · 冻结面 · ⛔ 不可留待日后」）；
> ③ `cep-ssp-e2e-demo` 的既有 requirement `cep-ssp-e2e-pipeline`（**能力边界**场景）的 `verification_scope` SHALL 由「明示『运行期无 SSP 消费者』」改为**条件化**（无 participating SSP 引擎 ⇒ 明示「运行期无消费者」；有 ⇒ 明示「运行期被消费」）⇒ `modified`
>   （该 SHALL 与「有引擎的 run」**直接互斥** —— 见 metis 歧义 #6）。
> 落点 = `openspec/changes/cep-ssp-l3-judgeability/specs/{cep-ssp-runtime,cep-core-contracts,cep-ssp-e2e-demo}/spec.md`。

**delta**: added cep-ssp-runtime · modified cep-core-contracts · modified cep-ssp-e2e-demo

**语义要求**:
- `cep-ssp-runtime-judgeability` | SSP 生产 run 的产物 SHALL 携带 **run 级** `judgeability`（值域恰 `{"judged","undecidable"}`）与三个 SSP 判别子（`ssp_id` / `ssp_violations` / `ssp_judgeable`）；四键 SHALL **仅在** run 内存在 participating SSP 引擎时写。`judgeability == "undecidable"` SHALL 等价于「本 run 的 SSP 观测不全落在模型已定义空间」（洞命中 ∨ 整条 flow 未声明），且 ⛔ SHALL NOT 被读成「一致性安全已证」。 | 判据可机判：产物层 | 一条注入成立且驱动的 L3 run，分别构造无洞 / 洞命中 / flow 未声明 | 四键齐备且 `judgeability` 与引擎计数一致；洞命中 ⇒ `ssp_violations>0 ∧ ssp_judgeable==false`；仅 flow 未声明 ⇒ `judgeability=="undecidable"` 而 `ssp_violations==0`（⛔ 不得判红）
- `cep-experiment-output-contract`（MODIFIED）| IC3 判定 SHALL 在三态之上把「语义不可判」作为 ⚪ 的**并列原因**：`judgeability == "undecidable"` ⇒ ⚪ 且原因 SHALL 可机判；`violation` 优先级不变（实测违例 ⛔ SHALL NOT 被 `undecidable` 压掉）| 判据可机判：三处判据输出面 | `undecidable` ∧ 两违例类均实测 0 / `undecidable` ∧ `mv=5` / `undecidable` ∧ `dv=not-collected` | 分别渲染 ⚪+`undecidable` / ❌+实测数+`undecidable` / ⚪+两原因并列；⛔ 任一形态不得出现「通过」字样
- `cep-ssp-e2e-pipeline`（MODIFIED）| 本能力的 `verification_scope` 限定语 SHALL 与**本 run 是否有 participating SSP 引擎**一致：无 ⇒ 明示「运行期无 SSP 消费者」；有 ⇒ 明示「SSP 在运行期被消费（档 0）」 | 判据可机判：产物 `verification_scope` | 同一 sink 分别跑无引擎 config 与 L3 载体 | 前者含「运行期无 SSP 消费者」、后者⛔ 不得含该句且含「运行期被消费」

> **本 change = SYN-4 的 S2（产物层判定面上抛）**。S1（`cep-ssp-l3-wiring`，Entry #577）已交付**引擎侧**四类出口 + 洞命中唯一族；S2 交付「**判据能从产物层读出来**」，即 `ADR-CEP-24` SU#9 的 **V-24-19 ③（产出侧）** 与 `ADR-CEP-06` SU#13 的判定面契约。
> ⚠️ **与 S1 的关键差别**：S1 零冻结面；S2 **有 7 件冻结面**（`experimental/metrics.schema.json` + `tools/{render_report,run_sweep,ab_compare}.py` + **3 个** `openspec/specs/cep-*/spec.md`）。
> ⚠️ **L3「达成」不在本 change 收口内**：`ADR-CEP-24` SU#9 的 V-24-20 ②③ 是**文档层人工评审**项（无机器闸）⇒ 本 change 只能陈述「V-24-18/19 的机器面已具备」。

## 架构依据

| 依据 | 内容 |
|---|---|
| `ADR-CEP-06` **SU#13**（台账 Entry #573） | 判定面「语义不可判」为**独立原因**：run 级 `judgeability`（**恰两值**）· 进 `properties` **不进** `required` · ⛔ 不得省略（新产出方须显式写 `judged`）· 含 SSP 判别子 ⇒ 必写（缺失/越界 ⇒ 判红，⛔ 回落 pass）· 旧产物豁免**仅限无判别子** · `ssp_judgeable == false ⇒ judgeability == "undecidable"`（单向；⛔ 不得用 `true` 反推 `judged`）· 三态优先级 `violation > not-applicable > pass`，`undecidable` 新增为 ⚪ 触发条件 · ⚪ 原因标识须**可机判** · ⛔ `judgeability` 不进 `_not_collected` · §⑧ 给 F5~F11 + 主 spec 同批对齐 + 持久面可区分 + fixture 正则放宽 |
| `ADR-CEP-24` **SU#9**（台账 Entry #575） | L3 三条准入条件：**V-24-18** 四类出口逐类可分；「未注入 / 空事件序列 ⇒ **不计** undecidable」而「整条 flow 未声明 ⇒ **计** undecidable 且 ⛔ 不得判红」· **V-24-19** ① 唯一可达族 = 洞命中（`:235`/`:250` 命中即判红，⛔ 不配族计数）② 洞命中 ⇒ `judgeability == "undecidable"`（**搬运**解释器既有 `judgeable` 比特）③ **产出侧**：含判别子的产物必须有 `judgeability`；载体 = `ssp_driven_protocol_engine.hh` / `e2e_metrics.hh`（`cep_e2e` 生产 sink，**当前未写四键任一**）/ `test_cep_ssp_experiment_emit.cc:127-130`（既有唯一 SSP 产出方）；待落地 = `render_report.py` 三态读取 + `metrics.schema.json` 的 `judgeability` 属性 |
| `ADR-CEP-06` 循证载体（`:894-906` / `:1150` / `:1198` / `:1209`） | 台账 7 字段集 + `metrics_sha256` 对账口径（决定 T5.6 的台账条目形态）；`judgeability` 进 properties 不进 required 的出处 |
| `ADR-CEP-20` 决策 6（档位） | **⛔ 本 change 不改**；`undecidable` 的 run ⛔ 不得被标为任何档位的「通过」、⛔ 不得表达成降档、⛔ 不得免除既有档位声明义务（V-24-20 ②③ = 文档层人工评审，无机器闸 ⇒ 登记人工项） |
| `ADR-CEP-12` §11 / `ADR-CEP-07A` SU 2026-11-26 | 实例级权威分区 + 协议标识符例外集：本 change **不动** `include/tlm/cep/protocol_instances.json` 与 `ssp.schema.json`；判别子只出**数据值** |
| `cep-ssp-l3-wiring`（已归档，Entry #577） | S1 交付：引擎四类出口计数 + `violations()` + 装配方注入 + L3 四模块载体 + `scripts/cep/ssp_l3_run.sh`（四模式）；⚠️ S1 收口时**明文禁止**写 `judgeability`（本 change 要翻转该断言） |
| **本仓实测（2026-12-01 勘察 · 11 条）** | ① `cep_e2e` sink 谓词 = `has_driver && has_responder && user_defined_bound`（`e2e_metrics.hh:138`）；L3 载体满足 ⇒ 产物已带 `cep_e2e_device: present` ② `e2e_metrics.hh` **不写四键任一**，且 `e2e_verification_scope()` 仍写「SSP 仅生成期生效（运行期无 SSP 消费）」—— S1 之后该句对**有引擎的 run** 是假陈述 ③ `SspDrivenProtocolEngine::dispatch()` **丢弃** `r.judgeable`（只累加 `violation_count`）⇒ 须补 `judgeable()` ④ `render_report.py` 的 `consistency_violations()` **已修** F4 形态，但 `run_sweep.py:79-81` 与 `ab_compare.py:68-70` **仍有** `if dv == "not-collected": return problems` 提前返回；两份各有 `if not _na:` 跳过；`ab_compare.py:278` **无条件**打印「✓ … 一致性闸门通过」 ⑤ `scripts/test/cep_e2e_reconcile_check.sh` **当前 rc=1**：`experimental/run-2026-11-30-ssp-l3/metrics.json` 已入库但台账无条目（**S1 遗留 orphan**）⑥ `ssp_l3_run.sh` 的 `assert_l3` 有 `if "judgeability" in m: bad.append(...)`（`:106-107`）+ 文案「⛔ 无 judgeability ⇒ S2 面」（`:114`）+ 头注释「⛔ 不写 judgeability」（`:12`）⇒ 须翻转 ⑦ `test_cep_ssp_experiment_emit.cc:127-130` 写三判别子但**缺** `judgeability`（ADR 明文要求实施批补写）⑧ 冻结面经 `FROZEN_GLOBS` 核对：`experimental/metrics.schema.json` · `tools/*.py`×3 · `openspec/specs/cep-*/spec.md`（本 change 命中 **3** 条：`cep-ssp-runtime` / `cep-core-contracts` / `cep-ssp-e2e-demo`）⇒ **7 件** ⑨ `include/tlm/cep/e2e_metrics.hh` / `ssp_driven_protocol_engine.hh` / `test/**` / `scripts/**` **均不在冻结面** ⑩ ⚠️ `configs/cep_event_maps/user/mesh_cap_ssp.events.json` 只声明 `request` / `writeback` ⇒ 若 `completion`/`snoop`/`snoop_resp` 在 L3 载体上被回调 ⇒ `flow_undeclared>0` ⇒ **11-30 重生成后大概率是 undecidable**（⛔ 未实测，列为 T5.0 前置勘察）⑪ `configs/cep_ssp_soc_minimal.json` 有 **2** 个引擎（`mesif_ssp`，repo-derived ⇒ 应属 out_of_scope ⇒ **不进** participating） |
| metis（2026-12-01 · 1 轮） | **24 条逐条处置见文末「metis 结论」段**（含 5 条**推翻**初稿决策：写键条件 / scope 条件化 / 五步链数 / `ssp_id` 多值 / `ssp_exit_classes`） |

## 范围

**In Scope（10 个任务 · 与 Acceptance 逐条对应）**

| # | 改动 | 说明 |
|:--:|---|---|
| **T5.0** | ⭐ **前置勘察（决定 AC-2② 的形态）** | 用 scratch 跑一次 L3 载体（⛔ 不写产物），读 `violations()` / `flow_undeclared()` / `not_injected()` / `empty_sequence()`。**决策树**：① `flow_undeclared>0` ⇒ 11-30 重生成后是 `undecidable`（**默认入库形态**）⇒ 台账 `ic3_reason` 必带 `undecidable`（持久面**免费闭合**），另需一条**真实 `judged` 正例**（另一 config 或单测）② 全 0 ⇒ 11-30 是 `judged` ⇒ 持久面由「对账闸条件判据 + 合成 fixture」覆盖。**本任务结果写进 design.md，⛔ 不得在实施期改口径** |
| **T5.1** | 引擎侧搬运 `judgeable` 比特 | `include/tlm/cep/ssp_driven_protocol_engine.hh`：`dispatch()` 内 `judgeable_ &= r.judgeable` + 暴露 `bool judgeable() const`。⛔ 不改既有计数语义 / `set_ssp_tables` 签名；⛔ 不给 `:235`/`:250` 配族计数（V-24-19 ①）；⛔ **不做** `ssp_internal_error` 暴露（登记「本次不做」，见 metis #7）|
| **T5.2** | ⭐ 生产 sink 写四键（**participating 判据**）+ scope **条件化** | `include/tlm/cep/e2e_metrics.hh`：① **participating 集** = run 内 `ready()==true` **且** `ssp_id ∈ 桥声明的 user:<id> 集合` 的 `SspDrivenProtocolEngine`（⛔ 不是 sink 谓词；`out_of_scope` / 未注入引擎**不进**）② 集非空 ⇒ 写 `ssp_id` / `ssp_violations` / `ssp_judgeable` / `judgeability`（口径见 D-2）③ `e2e_verification_scope(bool has_engine)` **条件化**：`false` ⇒ 逐字保持今日文本（含「运行期无 SSP 消费」）；`true` ⇒ 改为「SSP 在运行期被消费（档 0）」④ 头注释 `:15` 「运行期 **无** SSP 消费者」同步条件化 ⑤ `absent` 分支与无引擎分支**逐字不变**（零字节漂移）⑥ ⛔ 不把 `judgeability` 塞进 `_not_collected` |
| **T5.3** | schema 值域锁定（**冻结面**） | `experimental/metrics.schema.json`：加 `judgeability`（`enum` 两值 + 描述含「⛔ 不得读成通过」）；⛔ **不进 `required`**；⛔ 不动 13 必纳 |
| **T5.4** | ⭐ 三处判据输出面同批对齐（**冻结面**） | `tools/render_report.py` + `tools/run_sweep.py` + `tools/ab_compare.py`，**同一组**新增检查（metis 缺 AC #6）：① 三态读取（`undecidable` ⇒ `not-applicable`，`violation` 压过）② ⚪/❌ 原因标识**可机判**（badge 加 `data-reason`/`data-reasons`；并列时两个原因都出现）③ **F8** 判别子必写 ④ **F9** 单向交叉校验 ⑤ **F10** 只判**可证伪蕴含**（见 D-4；⛔ 不得要求 `undecidable ⇒ violations>0`）⑥ **F11** 旧产物豁免（仅无判别子）⑦ **F4 形态同批修**：删两处 `if dv=="not-collected": return problems` + 删两处 `if not _na:` 跳过 + `ab_compare` 无条件「通过」句条件化 ⑧ ⛔ `undecidable` 时不得渲染任何含「通过」字样的 badge/check 行 |
| **T5.5** | fixture 与一条命令 | `scripts/test/cep_ic3_report_states_check.sh`：F1~F4 保留 + 新增 **F5~F11**（含**三处工具各一条**），badge 正则放宽为 `<div class="(bad\|ok\|warn)"[^>]*>`；新增 **schema 解析式 fixture**（`judgeability` 在 properties / enum 恰两值 / ⛔ 不在 required）；`scripts/cep/ssp_l3_run.sh`：翻转 `assert_l3` 的 `:106-107` / `:114` / `:12` 反向陈述，改为「**必须**写且四键一致」+ 新增 scratch **负控模式**（洞命中 / flow 未声明各一，⛔ 不入库、零写盘；⚠️ 须**绕开 `gen_and_compare`** 用 scratch SSP，且须先验证 loader 接受「删掉一条 flow」——`[SSPENG-02]` 私有事件强制映射可能直接红；⚠️ 映射件里的 null / 空数组走 `empty_sequence` **不是**洞命中）|
| **T5.6** | ⭐ 入库证据刷新 + 台账闭合 | ① 用 `--out /tmp/...` 生成新产物（⚠️ `ssp_l3_run.sh --run` 对**已入库且字节不同**的 `$OUT/metrics.json` 会 `SSPL3-04` 拒绝覆盖）→ 替换 `experimental/run-2026-11-30-ssp-l3/` 两件 ② `test/cep_e2e_runs.jsonl` **补**条目（7 必填字段 + `metrics_sha256` 匹配 + `ic3_reason` 与 `judgeability` 一致 + `evidence_scope` 含档位词；`ic3_verdict` **仍只允许三词表**，⛔ 不新增 `undecidable` 作 verdict）③ `test/cep_e2e_run_tiers.json` 登记该 `run_id` = 档 0（`declaration_required`，T1/T2/T2b/T3 全过）④ `test/test_cep_ssp_experiment_emit.cc` 产物补写 `judgeability` ⑤ `scripts/test/cep_e2e_reconcile_check.sh` 加**条件判据**（`judgeability=="undecidable"` ⇒ `ic3_reason` 含 `undecidable`）+ `--mutations` 反例 ⑥ ⇒ reconcile **rc=0**（闭合 S1 遗留 orphan） |
| **T5.7** | spec **三**增量 | `openspec/changes/cep-ssp-l3-judgeability/specs/`：`cep-ssp-runtime`（ADDED）+ `cep-core-contracts`（MODIFIED：IC3 场景增补 `undecidable` 分支）+ `cep-ssp-e2e-demo`（MODIFIED：`verification_scope` 限定语**条件化**）|
| **T5.8** | ⭐ S1 反向陈述清扫（7 处）+ 归因登记 + 文档同步 | ① `scripts/cep/ssp_l3_run.sh`（`:12` / `:106-107` / `:114` / `:188`）② `docs/guide/cep-ssp-e2e-demo.md`（`:143` / `:159`）③ `include/tlm/cep/e2e_metrics.hh`（`:15` / `:56`）④ `scripts/test/cep_ssp_e2e_check.sh`（`:94` 的 `"运行期无 SSP"` 片段——⚠️ **条件化后仍绿**：该片段断言的是**无引擎**的 SYN-3 run，⛔ 不要改它）⑤ `test/test_cep_experiment_sink.cc`（`:168` 的 SINK-4——⚠️ **不改**：它断言的是无引擎的 fixture，条件化后仍绿）⑥ `openspec/specs/cep-ssp-e2e-demo/spec.md`（`:29` 的 SHALL ⇒ 走 T5.7 的 MODIFIED）⑦ 台账 `obj-cep-platform.md` 的历史 Entry（`:30369` / `:30428` 等）⇒ **append-only，⛔ 不回改**，由本 change 的归档 Entry **取代**。另：`test/cep_adr_structural_deferrals.json` 的 `invariant_attribution_dispositions` 登记 SU#13 §⑧ 判据（v3 schema，⛔ 新造 id）；文档同步 `include/tlm/cep/AGENTS.md` / `scripts/README.md` / `docs/REPO-MAP.md` |
| **T5.9** | ⭐ 五步链（**1 个授权 Entry + 2 次 `--update`**）+ 收口 | 依据：`--update` 只需一个存在的 Entry id，且**修改**冻结件不需要逐路径声明行（只有移出/排除才需要）⇒ **一个** Entry（#578 预登记范围）覆盖 **7 件**修改；但 **`--update` 必须跑 2 次**（实施期后一次 ⇒ 冻结闸在验证时能绿；归档期后一次 ⇒ spec 合并入集），两次清单**各自单独** commit（⛔ 台账与清单合并提交）。另加**spec↔实现一致性闸**（tools 支持 `undecidable` ⇔ 三个 main spec 含对应分支），把「同批」做成可机判 |

**Out of Scope**

- ⛔ **时序 / hop / 消息级延迟**（`ADR-CEP-25` 待起草）
- ⛔ **F7**（`ADR-CEP-24` 决策 6.2 对无手写孪生件的 user-defined SSP 不可满足）⇒ 仍挂
- ⛔ **`SYN-D2b`**（architect 待裁）
- ⛔ **档位升档**（V-24-20 ②③ = 文档层人工评审项，本 change 只**登记**）
- ⛔ **`tools/recommend.py`**（`SU#13` §①2 只点名三处判据输出面；`recommend.py` 是 A/B 决策辅助、**不在冻结面**）⇒ 登记 backlog
- ⛔ **既有 6 协议 / repo-derived SSP** 的 `judgeability`（作用域 = user-defined 生产路径；repo-derived 引擎属 `out_of_scope` ⇒ **不进** participating）
- ⛔ **`ssp_internal_error` 暴露**（静态不可达；半契约 + 死代码）⇒ 登记「本次不做」
- ⛔ 改 `include/tlm/cep/ssp.schema.json` / `configs/cep/std/*` / `experimental/preregistration.json`
- ⛔ **新造判据体系 / invariant id** · ⛔ **宣称「L3 已达成」**

## Why

**上一轮留下的洞**：S1 把 SSP 接上了生产（`set_ssp_tables` 生产调用方 ≠ 0），引擎侧也能数出四类出口。但**产物层什么都没有** —— `metrics.json` 里没有 `judgeability`，三处判据输出面也不知道「这次 run 的观测是否落在模型已定义空间内」。后果是：

> 一次跑在洞命中上的实验，两个违例类实测都是 0 ⇒ 判定面给 **✓ 通过**。而实际上那次实验的语义根本不可判。这不是「绿得不准」，是**绿得没有依据**。

`ADR-CEP-06` SU#13 §①1 把这件事写死：`SspInterpretation` 有 `judgeable` 比特，引擎**丢弃**了它，生产 sink **未写** `judgeability` ⇒ 判定面缺一个维度。本 change 把这个维度接出来。

**为什么必须同批修 F4 形态**：SU#13 §①2 明说「只改 `render_report.py` 就不算闭合」——`run_sweep` / `ab_compare` 的短路**同时**是既有活缺陷（`dv=not-collected ∧ mv=5` 漏报）。只补 `judgeability` 不修短路 ⇒ 同一代码路径「新值被忽略 + 旧洞未补」。

**为什么必须条件化 scope 而不是全局改写**：`verification_scope` 里的「运行期无 SSP 消费」对**无引擎**的 run（SYN-3 的 `run-2026-11-29-ssp-e2e`、`test_cep_experiment_sink.cc` 的 fixture）**仍然为真**。全局改写只是把一个方向的假陈述换成另一个方向的假陈述 —— 而且会让 `cep_ssp_e2e_check.sh:94` 与 SINK-4 假红。

**为什么必然触冻结面**：`SU#13` §⑧ 要求主 spec 同批对齐，而本 change 让「有引擎的 run 的运行期消费」成为事实 ⇒ `cep-ssp-e2e-demo` 的「明示运行期无消费者」SHALL 与之直接互斥 ⇒ 三个 main spec 都要动 ⇒ 加上 schema + 3 工具 = **7 件**冻结面。

**为什么判据可机判是硬要求**：SU#13 §② 把 `not-collected`（补采集链路）与 `undecidable`（改 SSP / 引擎）分开，理由就是「**修复路径相反**」。⚪ 态若只写自然语言，二者不可区分 ⇒ 使用者会修错东西。

## What Changes

1. **`include/tlm/cep/ssp_driven_protocol_engine.hh`**：`dispatch()` 累积 `judgeable_`（AND）+ 暴露 `judgeable()`。⛔ 不改既有计数语义 / 签名。
2. **`include/tlm/cep/e2e_metrics.hh`**：participating 判据 + 四键写入 + `e2e_verification_scope(bool has_engine)` + 头注释条件化。
3. **`experimental/metrics.schema.json`**：`judgeability` 进 `properties`（enum 两值），**不进 `required`**。
4. **`tools/{render_report,run_sweep,ab_compare}.py`**：同一组三态读取 + 原因标识 + F8/F9/F10/F11 + **F4 形态同批修复**。
5. **`scripts/test/cep_ic3_report_states_check.sh`**：F5~F11 + badge 正则放宽 + schema 解析式 fixture。
6. **`scripts/cep/ssp_l3_run.sh`**：翻转 S1 反向断言 + scratch 负控模式。
7. **`experimental/run-2026-11-30-ssp-l3/`**（重生成）+ **`test/cep_e2e_runs.jsonl`** + **`test/cep_e2e_run_tiers.json`** + **`test/test_cep_ssp_experiment_emit.cc`** + **`scripts/test/cep_e2e_reconcile_check.sh`**（条件判据 + 变异）。
8. **`openspec/changes/cep-ssp-l3-judgeability/specs/{cep-ssp-runtime,cep-core-contracts,cep-ssp-e2e-demo}/spec.md`**：ADDED + MODIFIED ×2。
9. **7 处 S1 反向陈述清扫** + `test/cep_adr_structural_deferrals.json` + 三份文档。

### 设计决策（builder 不得自行改口径）

- **D-1 谁是产出方**：`cep_e2e` sink（run 级）+ `test_cep_ssp_experiment_emit.cc`（既有 SSP 产出方，ADR 明文）。⛔ 不新造第二个生产 sink。
- **D-2 participating 集与写键条件（metis P0 #1）**
  - participating = run 内的 `SspDrivenProtocolEngine` 中满足「`ready()==true`」**且**「`ssp_id()` ∈ 桥声明的 `user:<id>` 集合」者。
    - ⛔ `out_of_scope` / 未注入引擎**不进**（否则 F9 会把它们误推成 undecidable，违反 V-24-18 ①）。
    - ⚠️ 未注入引擎在装配期已置 `bridge_failed`（装配失败 ⇒ 无产物）；未来即便非致命，规则仍是**不进** participating。
  - **集为空 ⇒ 四键一个都不写**（⇒ 与今日逐字相同，`run-2026-11-29-ssp-e2e` / `run-2026-11-09-*` 零字节漂移）。
- **D-3 run 级聚合口径（逐字照 ADR，不得自创）**
  - `ssp_violations` = **Σ** `violations()`；`ssp_judgeable` = **AND** `judgeable()`。
  - `judgeability = "undecidable"` **iff** `Σviolations > 0` **∨** `Σflow_undeclared > 0`；否则 `"judged"`。
    - 依据：V-24-19 ②（洞命中）+ V-24-18 ②（整条 flow 未声明 ⇒ **计** undecidable，⛔ 不得判红）。
    - ⛔ `not_injected` / `empty_sequence` / `out_of_scope` **不进入**判定（V-24-18 ①③）。
  - **零 dispatch 的 vacuous `judged`**：participating 非空但从未回调 ⇒ `judged`。⚠️ 此类 run 的 `verification_scope`（及台账 `evidence_scope`）SHALL 保留「样本未触达」限定语，⛔ 不得被读成「判过且没问题」。
  - **`ssp_exit_classes`（诊断字段，非 metric）**：写 `{not_injected, flow_undeclared, empty_sequence, out_of_scope}`（Σ）。⛔ 不是族计数、⛔ 不是 13 必纳 metric、⛔ 不进 `required`、⛔ 不进 `_not_collected`；**唯一用途** = 支撑 F10 的「`undecidable ∧ violations==0 ⇒ flow_undeclared>0`」判据（metis #7/#4 的降级采纳）。
  - **多引擎 `ssp_id`**：distinct id 恰 1 ⇒ 写该字符串；**多 distinct ⇒ ⛔ 不写 `ssp_id`**（另三键照写），并在台账 `evidence_scope` 登记「多引擎 ⇒ `ssp_id` 不可归因」。⛔ 不用逗号串（metis #6）。
- **D-4 F10 只判可证伪蕴含（metis P0 #4）**
  - `ssp_violations > 0 ⇒ ssp_judgeable == false`（仓内引擎语义保证：`violations_` 只来自洞命中且洞命中必置 `judgeable=false`）⇒ 违反即判红。
  - `judgeability == "undecidable" ∧ ssp_violations == 0` ⇒ **⛔ 不得判红**（flow 未声明的合法形态）。
  - 若保留 `ssp_exit_classes`：`undecidable ∧ violations==0 ⇒ flow_undeclared>0`（防「忘了写原因」）。
- **D-5 scope 条件化（metis P0 #2）**：`e2e_verification_scope(bool has_engine)`；`false` 分支**逐字保持今日文本**。
- **D-6 三处工具的检查是**同一组**（metis 缺 AC #6）：`run_sweep` / `ab_compare` 各有自己的 `preregistration_problems` 副本 ⇒ ⛔ 只改 `render_report`（否则 A/B 路径仍放行非法产物）。

## Acceptance

> 每条可机判；判据来源 = `ADR-CEP-06` SU#13 §③④⑥⑧ + `ADR-CEP-24` SU#9 V-24-18/19。

- [ ] **AC-1 写键条件（正例 + **单元负例**）**：L3 载体（participating 非空）⇒ 四键齐；`configs/cep_ssp_e2e.json`（无引擎）⇒ 四键**一个都不出现**，且其 `metrics.json` / `simulation_config.json` 与改造前**逐字相同**
- [ ] **AC-2 聚合三形态**：① 洞命中 ⇒ `undecidable ∧ ssp_violations>0 ∧ ssp_judgeable==false` ② 仅整条 flow 未声明 ⇒ `undecidable ∧ violations==0 ∧ ssp_judgeable==true`（⛔ 不得判红、⛔ 不得出现「洞」字样）③ 未注入 / 空事件序列 ⇒ **不计** undecidable ④ participating 非空但零 dispatch ⇒ `judged` 且 scope/`evidence_scope` 带「样本未触达」限定语
- [ ] **AC-3 F8 判别子必写（三处工具同组）**：含 `ssp_id`/`ssp_violations`/`ssp_judgeable` 任一而缺 `judgeability` 或值越界 ⇒ **三处** check 路径均判红（⛔ 回落 pass）
- [ ] **AC-4 F9 单向交叉校验（三处工具同组）**：`ssp_judgeable == false ⇒ undecidable`（违反 ⇒ 判红）；⛔ **不得**把 `ssp_judgeable==true ∧ undecidable` 判红
- [ ] **AC-5 F10 可证伪蕴含（三处工具同组）**：`ssp_violations>0 ⇒ ssp_judgeable==false`（违反 ⇒ 判红）；`undecidable ∧ violations==0` ⇒ **不判红**；若有 `ssp_exit_classes` ⇒ `undecidable ∧ violations==0 ⇒ flow_undeclared>0`
- [ ] **AC-6 F11 旧产物（正例 + 反例）**：缺 `judgeability` 且**无**判别子 ⇒ 不判红；含判别子而缺键 ⇒ 判红
- [ ] **AC-7 三态一致（F5）**：`undecidable` ∧ 两违例类实测 0 ⇒ `render_report` 报 ⚪、`run_sweep`/`ab_compare` **均不判绿、不打印「通过」**，原因标识含 `undecidable`
- [ ] **AC-8 原因可分（F6）**：`undecidable ∧ not-collected` ⇒ ⚪ **并列**两个原因（**可机判** badge 属性）；单独成立 ⇒ 只出现对应原因
- [ ] **AC-9 不得压掉实测违例（F7）**：`undecidable ∧ mv==5` ⇒ ❌ + 实测数 + `undecidable`；⛔ 文案不得作**协议违例**归因（fixture 级断言，见 AC-26）
- [ ] **AC-10 F4 形态同批补**：`dv=not-collected ∧ mv=5` ⇒ `run_sweep`/`ab_compare` **不得漏报**（三处短路除净：提前 return ×2 · `if not _na:` ×2 · `ab_compare` 无条件「通过」×1）
- [ ] **AC-11 schema 解析式 fixture**：解析 `experimental/metrics.schema.json` 断言 `judgeability` 在 `properties`、`enum` 恰两值、⛔ **不在** `required`
- [ ] **AC-12 scope 条件化**：**新产出的有引擎 run** 的 `verification_scope` ⛔ 不含「运行期无 SSP 消费」且含「运行期被消费」；无引擎 run **仍含**该句（⇒ `cep_ssp_e2e_check.sh:94` 与 `test_cep_experiment_sink.cc` SINK-4 **保持绿**，⛔ 不改那两个断言）
- [ ] **AC-13 zero-byte-drift（硬 AC）**：`git diff --name-only <base>..HEAD` **不含** `experimental/run-2026-11-29-ssp-e2e/` 与 `experimental/run-2026-11-09-*/`；且 `bash scripts/cep/ssp_e2e_run.sh --reproduce` **rc=0**（重生成并与入库件逐字节比较）
- [ ] **AC-14 `judged` 正例（真实产物）**：一条全部 flow 已声明且无洞的 run ⇒ `judgeability=="judged"`（若 T5.0 判定 11-30 为 undecidable，则须另配一条真实 `judged` 产物；⛔ 不得只留负例形态）
- [ ] **AC-15 真实负控（end-to-end）**：scratch 模式产出两条仿真器真实产物（洞命中 / flow 未声明），断言四键 + AC-2 ①②；⚠️ **须绕开 `gen_and_compare`**（scratch SSP）、⚠️ 须先证明 loader 接受「删掉一条 flow」（`[SSPENG-02]` 可能直接红）；全程 scratch · **零写盘**
- [ ] **AC-16 多引擎 `ssp_id` 形态**：多 distinct id（合成双 user-defined 引擎）⇒ `ssp_id` **不写**、另三键照写（用真实 config 或单测跑一次，⛔ 纸面决策）
- [ ] **AC-17 入库证据 + 台账闭合**：`--out /tmp/...` 生成 → 替换 `experimental/run-2026-11-30-ssp-l3/` 两件（⚠️ 直接 `--run` 会撞 `SSPL3-04` 覆盖保护）→ 台账条目（7 字段 + sha256 匹配 + `ic3_reason` 与 `judgeability` 一致 + `evidence_scope` 含档位词）→ 档位表 `declaration_required` → `bash scripts/cep/ssp_l3_run.sh --reproduce` **rc=0** → `bash scripts/test/cep_e2e_reconcile_check.sh` **rc=0**（闭合 S1 遗留 orphan）
- [ ] **AC-18 持久面（三者叠加）**：① `cep_e2e_reconcile_check.sh` 条件判据（`judgeability=="undecidable"` ⇒ `ic3_reason` 含 `undecidable`）② `--mutations` 加反例（删该词 ⇒ 必红）③ 若 T5.0 判定 11-30 为 undecidable ⇒ 真实入库行自动满足；`ic3_verdict` **仍只允许三词表**（⛔ 不新增 `undecidable` 作 verdict）
- [ ] **AC-19 既有产出方补键**：`test/test_cep_ssp_experiment_emit.cc` 产物含 `judgeability`（⇒ `cep_experiment_run.sh --ssp` 产物过 F8）
- [ ] **AC-20 主 spec 同批对齐（3 条，含反向 fixture）**：`cep-core-contracts` 的 IC3 场景含 `undecidable` 分支、`cep-ssp-e2e-demo` 的 `verification_scope` SHALL 已条件化、`cep-ssp-runtime` 含新 requirement；删任一分支 ⇒ 必红
- [ ] **AC-21 spec↔实现一致性闸**：tools 支持 `undecidable` ⇔ 三个 main spec 含对应分支（单向不一致 ⇒ 红）—— 把 metis 歧义 #7 的「同批」做成可机判
- [ ] **AC-22 归因登记**：`test/cep_adr_structural_deferrals.json` 的 `invariant_attribution_dispositions` 新增 SU#13 §⑧ 条目（v3 schema；⛔ 新造 id）；`scripts/test/cep_adr_structural_check.sh` rc=0
- [ ] **AC-23 fixture 正则放宽**：`<div class="(bad\|ok\|warn)"[^>]*>`（保留捕获组）⇒ F1~F4 **仍绿**
- [ ] **AC-24 五步链（1 Entry + 2 update）**：授权 Entry 先落 → 实施期产物 commit → `--update --authorized-by` → 清单单独 commit；归档期 spec 合并 commit → `--update --authorized-by` → 清单单独 commit；两次无参复验 rc=0；⛔ 台账与清单合并提交
- [ ] **AC-25 零回归**：`[cep]` 全绿 · `ctest` 全绿 · `scripts/test/cep_*.sh` **全绿（含 reconcile）** · `cep_freeze_check.sh` 无参 rc=0 · `agents_md_lint --all` rc=0 · `docs_sync_check --strict` rc=0 · `openspec validate --strict`
- [ ] **AC-26 表述纪律（fixture 级）**：仅 `undecidable` 时三态必须是 `not-applicable`、**不得**是 `violation`；`report.html` 在 `undecidable ∧ mv=5` 时 ❌ 文案 ⛔ 不得含「协议违例」；产物/文档零禁词：⛔「L3 已达成」「judged = 一致性安全已证」「undecidable = 违例」「已升档」「协议语义已验证」「时序已建」
- [ ] **AC-27 边界自证**：⛔ 不动 F7 / `SYN-D2b` / 档位语义 / 既有 6 协议 / `ssp.schema.json` / `configs/cep/std/*` / `preregistration.json`；V-24-20 ②③ **登记**为人工评审项

## Capabilities

- **判定面第一次能说「这次不可判」**：数据层多 `judgeability` + 可机判原因标识 ⇒「补采集链路」与「改 SSP/引擎」两条修复路径不再混同
- **`judged` 不被误读**：契约明确 `judged` ⇏「一致性安全已证」（`not-collected` / 档位 / 空序列 / 零 dispatch 都能独立阻断）
- **活缺陷同批关闭**：`dv=not-collected ∧ mv=5` 在 `run_sweep` / `ab_compare` 不再漏报（此前只有 `render_report` 修过）
- **台账回到可对账**：闭合 S1 遗留 orphan（`run-2026-11-30-ssp-l3` 入库未记账）⇒ 双向闸重新绿
- **零字节漂移被证明**：无引擎 run 的字节级不变由 `--reproduce` 与 `git diff` 双判据守住
- **首个能产出 `undecidable` 的产出方**落地（`SU#13` §③ 点名「L3 接线后的仿真器」）

## Impact

| 面 | 影响 |
|---|---|
| **新增文件** | `openspec/changes/cep-ssp-l3-judgeability/{proposal,design,tasks}.md` + `specs/{cep-ssp-runtime,cep-core-contracts,cep-ssp-e2e-demo}/spec.md` |
| **修改文件（非冻结）** | `include/tlm/cep/ssp_driven_protocol_engine.hh` · `include/tlm/cep/e2e_metrics.hh` · `test/test_cep_ssp_experiment_emit.cc` · `test/test_cep_ssp_l3_wiring.cc`（如需）· `scripts/test/cep_ic3_report_states_check.sh` · `scripts/test/cep_e2e_reconcile_check.sh` · `scripts/cep/ssp_l3_run.sh` · `test/cep_e2e_runs.jsonl` · `test/cep_e2e_run_tiers.json` · `test/cep_adr_structural_deferrals.json` · `scripts/test/cep_spec_tools_consistency_check.sh`（若新建的一致性闸）· `docs/guide/cep-ssp-e2e-demo.md` · `include/tlm/cep/AGENTS.md` · `scripts/README.md` · `docs/REPO-MAP.md` |
| **⛔ 明确不改** | `test/test_cep_experiment_sink.cc`（SINK-4 断言无引擎 fixture ⇒ 条件化后仍绿）· `scripts/test/cep_ssp_e2e_check.sh:94`（断言 SYN-3 无引擎 run）· 台账历史 Entry（append-only） |
| **冻结面（7 件）** | **实施期**：`experimental/metrics.schema.json` + `tools/render_report.py` + `tools/run_sweep.py` + `tools/ab_compare.py`（commit #1）· **归档期**：`openspec/specs/{cep-ssp-runtime,cep-core-contracts,cep-ssp-e2e-demo}/spec.md`（commit #2）⇒ hash 变更合计 **7**，`--update` 跑 **2** 次 |
| **入库产物** | `experimental/run-2026-11-30-ssp-l3/{metrics,simulation_config}.json` **重生成**（sha256 变 ⇒ 台账**新增**条目，⛔ 不回改旧条目） |
| ⚠️ **零字节漂移面（硬 AC）** | `experimental/run-2026-11-29-ssp-e2e/` 与 `run-2026-11-09-*` **必须逐字不变**（无 participating 引擎 ⇒ sink 走不变分支）⇒ 台账 `metrics_sha256` 不失配 |
| **既有实现** | S1 的四类出口 / 洞命中族 / 注入 fail-closed / `[cep][ssp][l3]` 11 用例 **零回归**；`test_cep_ssp_experiment_emit.cc` 的**拒绝产出**语义（洞命中 ⇒ 不产半套）不变 |
| ⚠️ **已测边界（登记）** | ① 多 distinct `ssp_id` ⇒ 不写该键（D-3）② 零 dispatch ⇒ vacuous `judged` + 限定语 ③ 本仓 `undecidable` **入库** run 的有无取决于 T5.0（若为 undecidable ⇒ 持久面免费闭合；若为 judged ⇒ 由 AC-18 条件闸 + 合成 fixture 覆盖，真跑入库另登记） |
| ⚠️ **已知残留（本次不做，记录）** | ① `tools/recommend.py` 不读 `judgeability`（非 ADR 点名面）⇒ backlog ② V-24-20 ②③ 文档层人工评审 ③ F7 ④ `SYN-D2b` ⑤ `ssp_internal_error` 暴露（静态不可达 ⇒ 半契约） |
| **表述纪律** | ✅ 可说「产物层判定面已上抛 `judgeability`（V-24-18/19 机器面）」「洞命中 / flow 未声明 ⇒ 该 run 不可判，⛔ ≠ 违例」；⛔ 不得说「L3 已达成 / judged = 一致性安全已证 / undecidable = 违例 / 已升档」 |

## metis 结论

> **metis 1 轮**（2026-12-01 · planner 固定审查者）· 输入 = 本草稿初版 + 两份 ADR SU + 本仓实测。
> ⚠️ metis 输出是**材料**不是判据；下表「处置」= 本 change 的落点。**5 条推翻初稿决策**已加粗标注。

| # | metis 分类 | 处置 | 落点 |
|:--:|---|---|---|
| 1 | **P0** · 写四键条件应为「participating engine 非空」而非 sink 谓词（`cep_ssp_e2e.json` 谓词成立但无引擎 ⇒ 会写假键）| ✅ **推翻初稿，采纳**：participating = `ready()==true` ∧ `ssp_id ∈ user:<id> 集合`；集空 ⇒ 四键一个不写 | D-2 + AC-1（含单元负例）|
| 2 | **P0** · `verification_scope` 不能全局改写（无引擎 run 的「运行期无 SSP 消费」**仍为真**）；且 `cep-ssp-e2e-demo/spec.md:29` 的 SHALL 与本 change 互斥 ⇒ **冻结面第 7 件** | ✅ **推翻初稿，采纳**：`e2e_verification_scope(bool has_engine)` 条件化 + `cep-ssp-e2e-demo` 走 MODIFIED | D-5 + T5.7 + AC-12 + AC-20 |
| 3 | **P0** · 须**先实测** 11-30 的四出口计数再定 AC-2② 是「负控形态」还是「默认入库形态」（映射件只声明 request/writeback ⇒ 大概率 `flow_undeclared>0`）| ✅ **采纳**：T5.0 前置勘察 + 决策树；结果写进 design.md，⛔ 实施期不得改口径 | T5.0 + AC-2 + AC-14 + Impact ③ |
| 4 | **P0** · F10 只判**可证伪蕴含**（`violations>0 ⇒ judgeable==false`）；⛔ 不得要求 `undecidable ⇒ violations>0`（会把 flow 未声明的合法形态判红）| ✅ **采纳** | D-4 + AC-5 |
| 5 | **P0** · 三处工具的检查必须是**同一组**（`run_sweep` / `ab_compare` 各有 `preregistration_problems` 副本）| ✅ **采纳** | D-6 + T5.4 + AC-3/4/5 |
| 6 | **P1** · 两条完整五步链是流程冗余（`--update` 只需一个 Entry；**修改**冻结件不需逐路径声明）⇒ 合并为「1 个授权 Entry + 2 次 `--update`」；若坚持两条链须加「spec↔实现一致性」闸 | ✅ **部分推翻初稿，采纳**：**1 个** Entry 覆盖 7 件；但 **`--update` 保留 2 次**（实施期后一次 ⇒ 冻结闸在验证时能绿；归档期后一次 ⇒ spec 入集），并**新增** spec↔实现一致性闸 | T5.9 + AC-21 + AC-24 |
| 7 | **P1** · `ssp_id` 逗号串是「标量里走私列表」⇒ 多 distinct 应**不写** `ssp_id`，另三键照写 + 台账登记「不可归因」 | ✅ **推翻初稿，采纳** | D-3 + AC-16 |
| 8 | **P1** · `ssp_exit_classes` 是新契约（无 ADR 字段授权）⇒ 删或降级为「只服务 F10 举证」；`ssp_internal_error` 直接登记「本次不做」 | ✅ **降级采纳**：保留为**诊断字段**（⛔ metric / ⛔ required / ⛔ `_not_collected`）+ 登记 `ssp_internal_error` 不做 | D-3 + Out of Scope |
| 9 | **P1** · 补齐所有 S1 时代的反向陈述（8 处文件）；台账历史 Entry append-only ⇒ 用新 Entry 取代 | ✅ **采纳**：7 处清单 + `test_cep_experiment_sink.cc` / `cep_ssp_e2e_check.sh` **明确不改**（条件化后仍绿）| T5.8 + Impact「⛔ 明确不改」|
| 10 | **P1** · 持久面须「条件判据 / 自测反例 / 真实行」至少其一；`ic3_verdict` ⛔ 不得新增 `undecidable` 作 verdict | ✅ **采纳（三者叠加）** | AC-18 + T5.6 |
| 11 | **P1** · `ssp_l3_run.sh --run` 对已入库且字节不同的产物会 `SSPL3-04` 拒绝覆盖 ⇒ AC-14 须写成「`--out` 生成 → 替换 → 台账 → `--reproduce` rc=0」 | ✅ **采纳** | T5.6 ① + AC-17 |
| 12 | **P2** · schema 改动配**解析式 fixture**（仓内无 JSON Schema 校验器，只改文件 = 无效改动）| ✅ **采纳** | T5.5 + AC-11 |
| 13 | **P2** · 表述纪律须落到 fixture 级（`undecidable` 不得判 `violation`；❌ 文案不得含「协议违例」）| ✅ **采纳** | AC-26 |
| 14 | 隐藏意图 · 「三处一致」应是第一类 AC 而非并列 fixture | ✅ **采纳**：AC-3/4/5/7 均标「三处工具同组」 | AC-3~AC-7 |
| 15 | 隐藏意图 · 隐含目标是清 S1 两笔账（orphan + F4 短路）| ✅ **采纳**：AC-10 + AC-17 把两者写成必达 | AC-10 / AC-17 |
| 16 | 隐藏意图 · negative control 承担 `judged` 之外所有形态的举证责任 | ✅ **采纳**：AC-15 写成必达（含绕开 `gen_and_compare` 的可行性说明）| AC-15 |
| 17 | 隐藏意图 · 硬底线是 zero-byte-drift（台账 append-only + sha256）| ✅ **采纳**：AC-13 用 `git diff` + `--reproduce` 双判据 | AC-13 |
| 18 | 歧义 · `judged` 的 else 分支覆盖什么（零 dispatch 的 vacuous judged）| ✅ **采纳**：显式声明 + 强制「样本未触达」限定语 | D-3 + AC-2④ |
| 19 | 歧义 · 多引擎不止一例（`cep_ssp_soc_minimal.json` 有 2 个，但属 `out_of_scope`）| ✅ **采纳**：participating 定义显式排除 `out_of_scope` | D-2 + AC-16 |
| 20 | 歧义 · 「同批」= 同一 change 还是同一 commit | ✅ **采纳**：同 change 内先后落 + **可机判一致性闸**（AC-21）消除漂移窗口 | AC-21 |
| 21 | 边界 · 引擎在场但未注入 ⇒ 装配失败（现形态）；未来非致命时须**不进** participating | ✅ **采纳**：D-2 写明该规则 | D-2 |
| 22 | 边界 · `out_of_scope` 引擎不进聚合 / 不进 `ssp_id` | ✅ **采纳** | D-2 + T5.0 |
| 23 | 边界 · 映射件里的 null / 空数组走 `empty_sequence` **不是**洞命中（负控别选错路线）| ✅ **采纳**：AC-15 写明 | AC-15 |
| 24 | 边界 · 合法形态 `undecidable ∧ judgeable==true ∧ violations==0` 三工具必须 ⚪ + `undecidable`，⛔ 不得判红、⛔ 不得显示「洞」字样 | ✅ **采纳** | AC-2② + AC-4 + AC-5 |

> **不采纳 0 条**；**推翻初稿 5 条**（#1 写键条件 · #2 scope 全局改写 · #6 五步链条数 · #7 `ssp_id` 逗号串 · #8 `ssp_exit_classes` 新契约）。
