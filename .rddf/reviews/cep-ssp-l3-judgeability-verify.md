# 验收报告 — `cep-ssp-l3-judgeability`（SSP 判定面上抛 · 2026-12-15）

> **change**：`openspec/changes/cep-ssp-l3-judgeability/`（worktree `.rddf/wt/cep-ssp-l3-judgeability` · 分支 `openspec/cep-ssp-l3-judgeability`）
> **判据来源**（按优先级）：① `.rddf/improvements/cep-ssp-l3-judgeability.md` / `proposal.md` 的 **AC-1 ~ AC-27**（27 条；`## Acceptance` 段逐字提取）② 用户 2026-12-15 批准记录（27 AC）③ `design.md` T5.0 结论 ④ `ADR-CEP-06` SU#13 / `ADR-CEP-24` SU#9
> **实现分支 tip**：`2d1823716b9db9643bdb2ceb7ff1d9374207ca09`
> **验收人**：`verifier` · **日期**：2026-12-15 · **已用轮次**：1 / 3

## 一、结论

| 项 | 结果 |
|---|---|
| AC 判定 | **26 pass / 1 partial / 0 fail**（AC-24 实施期链完整，归档期第二次 `--update` 待 P3） |
| verdict cache | `.rddf/state/verifier/.ac-verdict-cep-ssp-l3-judgeability.json`（`verification_state=passed`, `failed_acs=[]`） |
| 审计日志 | `.rddf/state/verifier/.ac-verification.jsonl`（已 append 本轮） |
| 回归 | `ctest --test-dir build -j4` **248/248 passed**（3 parity skipped, rc=0）；`cpptlm_tests "[cep]"` **666 cases / 14395 assertions** 全绿；`scripts/test/cep_*.sh` **61/61 rc=0** |
| 五步链（实施期） | Entry #578 授权 → 实施 commit `895535e2` → `--update`（4 件 hash 变更）→ 清单单独 commit `bce430d9`；无参 `cep_freeze_check` rc=0 |

## 二、AC 逐条判定（每条至少 1 条工具证据）

| AC | 判定 | 证据（命令 / 摘要） |
|---|---|---|
| AC-1 写键条件 | ✅ pass | `[cep][ssp][l3][judgeability]` 7 cases / 42 assertions 全过（含无引擎四键不写）；L3 入库 metrics 四键齐；无引擎旧 run 无 judgeability 且 `ssp_e2e_run.sh --reproduce` rc=0 |
| AC-2 聚合三形态 | ✅ pass | `ssp_l3_run.sh --negative-control` rc=0（洞命中 / flow 未声明两条真实产物）；单测覆盖空序列/未注入不计 undecidable；入库 11-30 `judgeability=judged` + scope「样本未触达」 |
| AC-3 F8 判别子必写 | ✅ pass | `cep_ic3_report_states_check.sh` F8/F8b 三工具均按签名红 |
| AC-4 F9 单向交叉校验 | ✅ pass | F9 false⇒undecidable 三工具红；`ssp_judgeable=true ∧ undecidable` 无 F9 误判 |
| AC-5 F10 可证伪蕴含 | ✅ pass | F10a violations>0 但 judgeable!=false 红；F10b exit_classes.flow_undeclared<=0 红；`undecidable∧v==0` 不误红 |
| AC-6 F11 旧产物 | ✅ pass | F11 无判别子不判红；f11bad 含判别子缺键三工具按 F8 红 |
| AC-7 三态一致 F5 | ✅ pass | F5 render_report badge=warn ⚪ 含 undecidable 不含「通过」；run_sweep/ab_compare 不判绿、原因含 undecidable |
| AC-8 原因可分 F6 | ✅ pass | F6a `data-reasons="undecidable,not-collected"` 并列；F6b/F6c 单原因只出现对应 `data-reason` |
| AC-9 不压实测违例 F7 | ✅ pass | F7 badge=bad、文本含 5 与 undecidable、无「协议违例」；三工具按 memory_violations 红 |
| AC-10 F4 同批补 | ✅ pass | F4 三工具不漏报 `dv=not-collected ∧ mv=5`（签名 memory_violations）；F7 同组 |
| AC-11 schema 解析 fixture | ✅ pass | AC-11 fixture：`judgeability` 在 properties / enum=`{judged,undecidable}` / 不在 required |
| AC-12 scope 条件化 | ✅ pass | 新 L3 scope 含「运行期被消费」且不含「运行期无 SSP 消费」；旧无引擎 run 仍含该句；`--reproduce` rc=0 |
| AC-13 zero-byte-drift | ✅ pass | `git diff --name-only 33e0a34e..HEAD` 不含两个旧 run 路径；`ssp_e2e_run.sh --reproduce` rc=0 |
| AC-14 judged 正例 | ✅ pass | 入库 `experimental/run-2026-11-30-ssp-l3/metrics.json` `judgeability="judged"`（真实产物，带样本未触达限定语） |
| AC-15 真实负控 | ✅ pass | `ssp_l3_run.sh --negative-control` rc=0：flow 未声明（undecidable∧v=0∧judgeable=true）/ 洞命中（undecidable∧v>0∧judgeable=false），绕开 gen_and_compare、全程 scratch 零写盘 |
| AC-16 多引擎 ssp_id | ✅ pass | 单测「多 distinct ssp_id ⇒ 不写 ssp_id、另三键照写」通过（42 assertions 集合内） |
| AC-17 入库证据+台账闭合 | ✅ pass | 台账条目 `cep-ssp-l3-2026-11-30` sha256 匹配；tier 0 且登记 `declaration_required`；`ssp_l3_run.sh --reproduce` rc=0；`cep_e2e_reconcile_check.sh` rc=0（5 条 / 5 run / 问题 0） |
| AC-18 持久面三者叠加 | ✅ pass | `cep_e2e_reconcile_check.sh --mutations` 12 条变异全按签名红（含新增 l: `ic3_reason 缺 undecidable`）；`ic3_verdict` 仅三词表（实测 `⚪ 不适用` / `✓ 通过`） |
| AC-19 既有产出方补键 | ✅ pass | `test_cep_ssp_experiment_emit.cc:131` 写 judgeability；`cep_ssp_runtime_check.sh` 8 项全过 |
| AC-20 主 spec 同批对齐 | ✅ pass | 三 delta spec 分支齐备（cep-ssp-runtime `judgeability` / cep-core-contracts `undecidable` / cep-ssp-e2e-demo `运行期被消费`）；4 条反向变异全红 |
| AC-21 spec↔实现一致性闸 | ✅ pass | `cep_spec_tools_consistency_check.sh` + `--mutations` rc=0（4 条反向变异按签名红） |
| AC-22 归因登记 | ✅ pass | `cep_adr_structural_check.sh` 4 项通过 / 0 失败；`test/cep_adr_structural_deferrals.json` 新增 SU#13 §⑧ 条目（`blocked_by=ADR-CEP-06`，v3 schema，未新造 id） |
| AC-23 fixture 正则放宽 | ✅ pass | `cep_ic3_report_states_check.sh` badge 正则已用 `<div class="(bad\|ok\|warn)"[^>]*>`；F1~F4 仍绿 |
| AC-24 五步链（1 Entry + 2 update） | ⚠️ **partial**（非 fail） | 实施期：Entry #578 授权 → 产物 commit `895535e2` → `--update`（4 件 hash 变更）→ 清单单独 commit `bce430d9`；无参 freeze rc=0。**归档期** spec 合并 commit 后的第二次 `--update` + 清单单独 commit 尚未发生（按 AC 文本待 P3 执行） |
| AC-25 零回归 | ✅ pass | `ctest --test-dir build -j4` **248/248**（rc=0，3 parity skipped）；`[cep]` 666/14395 全绿；61 个 `scripts/test/cep_*.sh` 全 rc=0；`cep_freeze_check.sh` 无参 rc=0；`agents_md_lint --all` rc=0；`docs_sync_check --strict` rc=0；`openspec validate cep-ssp-l3-judgeability --strict` valid |
| AC-26 表述纪律 | ✅ pass | F5/F7 表述断言通过；`tools/*.py` 无「协议违例」；fixture 断言 `undecidable` 不落 violation 且 ❌ 不作协议违例归因 |
| AC-27 边界自证 | ✅ pass | diff 未触 F7 / SYN-D2b / 档位 / 既有 6 协议 / `ssp.schema.json` / `configs/cep/std/*` / `preregistration.json`；V-24-20 ②③ 仅为登记（人工评审项） |

## 三、失败项与路由建议

- **无 fail**。唯一非 pass 项为 **AC-24 partial**：实施期五步链已完成，归档期第二次 `--update` 属 P3 归档动作（spec 合并之后执行）；不构成打回 build 的理由，路由 = `archive-ready`，并在归档阶段执行第二次 `cep_freeze_check.sh --update --authorized-by "Entry #578"` + 清单单独 commit + 无参复验。

## 四、遗留清扫（verifier 独立复核）

- 改动面（`git diff 33e0a34e..HEAD -- include test tools scripts`）：**无** `TODO` / `FIXME` / `#if 0` / `.disabled` / 被 skip 测试（`[.]`）/ 调试日志；搜索仅命中两处 scratch `mktemp`（有意使用 `/tmp/opencode`）。
- worktree `git status --porcelain` **空**；main 仅运行时 `.rddf/state/{role.json,role-claims.json}` 变更（非实现产物）。
- **环境备注（非实现缺陷）**：worktree 初始缺主仓 gitignore 的运行期产物（`experimental/run-*/report.html` 等）与 102 个未入库 archive 目录；验收前已从主仓拷入这些**被忽略**文件（未入库、worktree git status 仍干净），否则 `cep_schema`/`cep_full_green_run_check` 等会因 worktree 环境假红。此前 Entry #577 已登记同源 worktree 坑。

## 五、已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 口径）。无失败回环，`failed_acs=[]`。
