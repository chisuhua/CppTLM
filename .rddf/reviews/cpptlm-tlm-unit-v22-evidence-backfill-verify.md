# 验收报告 — `cpptlm-tlm-unit-v22-evidence-backfill`

> **判定**：✅ **PASS**（10/10 判据通过 · 0 不通过 · 0 未取证）
> **角色**：verifier · **日期**：2026-12-11
> **实现分支**：`openspec/cpptlm-tlm-unit-v22-evidence-backfill` · **tip**：`e1abbb9d`
> **verdict cache**：`.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-v22-evidence-backfill.json`（`verification_state: passed`，`failed_acs: []`）

> 📌 **计数口径更正（2026-12-13 · architect · 更正块 + 内联标注，原值保留于文首）**：本报告的 `[v22-10]` 计数为 **2 例 / 8 assertions**（原记「3 例 10 assertions」）—— 第 3 例即 **AC-5** 的 `exclude` 顺序载体（用例名 `V22-10: group: 命中歧义名且该名在 exclude 列表 ⇒ 仍硬错误`），已于 2026-12-13 随 change `cpptlm-tlm-unit-b7-ambiguity-implementation` 归档**归位**到 **B-7 / V22-21 面**（tag `[b7-ambiguity]` · 新用例名 `B7 T7: group: 命中歧义名且该名在 exclude 列表 ⇒ 仍硬错误（判定在过滤前）` · `test/test_tlm_unit_json_assembly.cc:1641`）⇒ `[v22-10]` 现为 **2 例**（两平面用例）· 联合过滤 `[v22-10],[v22-2],[v22-23]` 现为 **4 例 / 19 assertions**（原记 5 例 21 assertions ⇒ 差值恰为被归位的那 1 例 / 2 assertions）。
> ⚠️ **本报告的变异判定（M1 / M2 / M2b）其判定对象为两平面用例 ⇒ 未受该归位影响 ⇒ 各行结论不变**；本次仅更正**用例计数与过滤口径**（下表 `:21` / `:38` / `:47` 三处内联标注同此说明）。**验收判定（✅ PASS · 10/10）本身不变**。

## 0. 判据来源

| 序 | 来源 | 采用情况 |
|---|---|---|
| 1 | 用户本次验收条件 | 无额外口头条件（用户口令「切 verifier 走 AC 验收」= 走标准流程） |
| 2 | `openspec/changes/cpptlm-tlm-unit-v22-evidence-backfill/proposal.md` 的 `## Acceptance` | **采用**：AC-1 ~ AC-10（10 条，与 improvement 的 `## Acceptance` 一致） |
| 3 | 本次变更自我承诺（commit `e1abbb9d`） | 与 AC 一致，无额外承诺 |
| 4 | ADR `Verification` 章 | 不适用（本 change 不改 ADR；V22 判据回填归 architect） |

## 1. 逐条判定

| AC | 判定 | 置信度 | 核心证据 |
|---|---|---|---|
| **AC-1** V22-10 两平面取证 | ✅ pass | 0.92 | `[v22-10]` **2 例** 8 assertions 绿（📌 计数口径更正见文首：原记 3 例 10 assertions —— `exclude` 顺序载体已归位到 `[b7-ambiguity]` · B7 T7）；两平面断言**具体守卫文案** + `source=inner-assembly` + `src_full -> dst_full`；**M1** 仅 Packet 红；**M2b** 仅通用红（`r.ok`→true、stderr 空） |
| **AC-2** V22-2 未准入夹具 | ✅ pass | 0.95 | 用例内 `REQUIRE_FALSE(is_param_admitted("UnadmittedLeafUnit"))` 自证；两份拓扑 `"ok/0/pkt_out"` 相等；**M3** ⇒ `"ok/0/pkt_out" == "ok/0/no-pkt_out"`（仅未准入+无 params 红） |
| **AC-3** 顺序依赖 | ✅ pass | 0.95 | `[port-decl]` **单跑** 2 例 4 assertions 绿（AC-1 用例已补 `ensure_registered()`） |
| **AC-4** V22-23 变异载体 | ✅ pass | 0.93 | **M4**（注释 `sim_module.hh:81` `set_host`）⇒ 4 条 `CHECK` 全红：`nullptr` / `0==1` / `"leaf"` / `0==1`（8 assertions, 4 failed） |
| **AC-5** `exclude` 顺序载体 | ✅ pass | 0.90 | `group:g` 命中 `dup` + **连接内** `exclude:["dup"]` ⇒ 硬错误 + stderr 含「命中跨层同名实例」；实现顺序 `:1073`/`:1096` 早于 `:1115`；handoff §4 已登记待 architect 裁定「期望 or 缺陷」—— 📌 该用例已于 2026-12-13 归位到 `[b7-ambiguity]`（B7 T7），且语义已由 `ADR-X.22` 2026-12-11 SU「裁决二」裁定为**期望**（命中判定 SHALL 在 `exclude` 过滤**之前**）⇒ 本项**已闭合** |
| **AC-6** NIT-1 收口 | ✅ pass | 0.90 | handoff §5 登记移交位置（`.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-handoff.md`）+ 日期 **2026-12-11** |
| **AC-7** tag/回归/计数 | ✅ pass | 0.95 | `--list-tests "[json-assembly]"` = **44**（基线 39，差值 5 = 新增数）；新增 5 例 tag **5/5** 含 `[json-assembly]`；`[json-assembly]` **44 例 225 assertions 全绿**；既有配置 **10/10 rc=0** |
| **AC-8** 交接包路径 | ✅ pass | 0.92 | `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-handoff.md`（9603 B）；§0 结论 / §1 V22-10 / §2 V22-2 / §3 V22-23 / §4 exclude / §5 AC-6 / §5.1 AC-7 / §6 AC-10 / §7 遗留 |
| **AC-9** 登记行 | ✅ pass | 0.85 | `.rddf/improvement-suggestions.md:160` 有登记行，与同批 ① / ③ 体例一致（⚠️ 状态列滞后见 §3） |
| **AC-10** 验收工作量 | ✅ pass | 0.90 | handoff §6 逐项列变异次数与重建成本（M4 全量 88 目标 ~40 min）；实际取证为变异反证，未降级为读码 |

## 2. 独立复核的关键结论（verifier 自己重跑）

为免「采信 builder 自述」，以下均在 **worktree（提交 tip `e1abbb9d`）** 上重新执行：

| 复核项 | 命令 | 结果 |
|---|---|---|
| 未变异基线 | `cpptlm_tests "[v22-10],[v22-2],[v22-23]"` | ✅ **4 例** 19 assertions 全绿（📌 计数口径更正见文首：原记 5 例 21 assertions —— `exclude` 顺序载体已归位到 `[b7-ambiguity]`） |
| **M2b**（`module_factory.cc:2170` → `false &&`） | 增量构建 + `"[v22-10]"` | ✅ **仅通用平面红**（`r.ok` 变 true / stderr 空）⇒ `:2170-2174` 是承重守卫 |
| **M1**（`:2019` → `false &&`） | 增量构建 + `"[v22-10]"` | ✅ **仅 Packet 平面红**（文案断言失败；装配仍失败但改由 `:2252` `s_bind_guard` 兜住） |
| **M3**（端口注册移入 `set_config`） | 增量构建 + `"[v22-2]"` | ✅ `"ok/0/pkt_out" == "ok/0/no-pkt_out"` |
| **M4**（注释 `sim_module.hh:81`） | **全量重建 88 目标** + `"[v22-23]"` | ✅ 4 条 `CHECK` 全红 |
| 变异恢复 | `git diff --stat -- src/ include/ test/` + `grep -rn V-MUT` | ✅ 全空 / 0 命中 |

## 3. 事实更正与遗留（不阻塞判定）

1. **AC-1 ② 的行号不成立**：AC 文本写「通用平面 `src/core/module_factory.cc:1250-1262`」，但 **M2**（关掉 B-9）后 `[v22-10]` **2 例** 8 assertions 全绿（📌 计数口径更正见文首：原记 3 例 10 assertions）⇒ B-9 对本场景**不承重**；实际承重 = **`:2170-2174`**（Step 7c 暴露端口路径）。
   ⇒ AC 的**实质要求**（「对各自**实际**承重守卫的变异判红且绑定具体 case 名」）已满足，故判 pass；行号更正已写进 `design.md` §1.2 / handoff §1 并移交 architect。
   ⚠️ **该文本更正需回落到 improvement 文件**（`.rddf/improvements/**` = planner 写集，本角色不改）⇒ 交 planner / architect 处理。
2. **Packet 平面有两道防线**：M1 只让**文案**变化（第一道 `:2019` 被关后由 `:2252` `s_bind_guard` 兜住），因此用例的断言绑在第一道守卫的具体文案上是**正确**的（能区分子场景）。
3. **`.rddf/improvement-suggestions.md:160` 的状态列滞后**（写「🟡 待审查」，实际 improvement 已「✅ 已批准」）—— 属 planner 写集，本角色不改；不阻塞 AC-9（其判据只要求「有登记行 + 体例一致」）。
4. **`exclude` 语义待 architect 裁定**：歧义硬错误**先于** `exclude` 过滤，由此 `exclude` 挡不住跨层同名硬错误 —— 期望 or 缺陷由 architect 定（见 handoff §4）。这是**设计问题**，不是本 change 的缺陷。

## 4. 遗留清扫复核（本次 change 范围内）

| 检查项 | 命令 | 结果 |
|---|---|---|
| TODO / FIXME / XXX / HACK（新增行） | `git diff e1abbb9d^ e1abbb9d \| grep "^+" \| grep -E "TODO\|FIXME\|XXX\|HACK"` | ✅ 0 |
| 注释掉的代码（新增行） | 同上筛 `// std::` / `// auto ` / `// if (` | ✅ 0 |
| 临时探针 / 变异残留 | `grep -rn "TEMP-PROBE\|V-MUT\|temp-probe" test/ src/ include/` | ✅ 0（M4 恢复后复核） |
| 被 skip 的测试 | `grep -rn "\.skip\|Catch::Skip\|SKIP("` | ✅ 0 |
| 临时调试日志 | `grep -n "static FILE\* diag"` | ✅ 0 |
| 实现面变更 | `git diff --stat -- src/ include/`（相对基线 `5bacf2d9`） | ✅ 0（零实现改动，与 change 声明一致） |
| `openspec validate --strict` | `openspec validate cpptlm-tlm-unit-v22-evidence-backfill --strict` | ✅ valid（`skip_specs: true`，零 delta） |

## 5. 失败项与路由

**无失败项** ⇒ 无需路由，`route = archive-ready`。

## 6. 已用轮次

| 轮次 | 日期 | 结论 |
|---|---|---|
| 1 | 2026-12-11 | ✅ PASS（10/10）· 0 不通过 · 0 未取证 |

（上限 `RDDF_VERIFIER_MAX_LOOPS=3`；本轮即通过 ⇒ 未消耗重试额度。）

## 7. 归档前置

- verdict cache 的 `codebase_commit` = 分支 tip `e1abbb9d`（≡ `archive_gate_check` 的 freshness 锚点）⇒ 归档门可直接命中。
- 归档会因 `skip_specs: true` **不合并任何 delta**（与本 change 边界一致）。
