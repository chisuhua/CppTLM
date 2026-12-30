# ADR-X.28 收口审稿报告（change 归档后 Tier 2 收口补丁）

- **对象**：`docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md`（v0.3 Proposed → v0.4 Accepted）与 `docs/adr/README.md`（生成区间重生成）
- **base commit**：`29c52789`（未提交工作树 diff 基线；补丁落盘后随本批入库）
- **意图陈述**：change `cpptlm-tlm-unit-regblock-spec-single-source` 于 2026-12-30 归档并验收通过（verifier `passed`、`failed_acs=[]`，验收报告 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md` 已入库 commit `29c52789`）。按 `ADR-GOV-01` D5/D7（Verification 被触达 ⇒ Tier 2 + oracle→critic 双审 + consumer）对 ADR-X.28 收口：Status `Proposed`→`Accepted`、Metadata 回填（关联 change / AC 映射）、V28-1~V28-8 核销 `[x]`、追加 `## Status Update` 与 `## 修订记录`、`gen_adr_index.py --write` 重生成 README 生成区间。
- **语义比较基线**：相对 base `29c52789`，仅改 `## Status` 行、Metadata「关联 change / AC 映射」两行、V28-1~V28-8 行首勾选框，并新增 append-only `## Status Update` 与 `## 修订记录`、重生成 README 生成区间；D28-1~D28-6 决策正文、Context、Consequences、Alternatives、Verification 判据文本（去行首勾选框后逐字一致）、`ADR-X.27` 与既有审稿记录 `.rddf/reviews/ADR-X.28.md` 零 diff；新 SU 仅记录归档/验收/状态事实，不新增或取代任何 SHALL 或判据义务 ⇒ 按 D0「有效语义 = 正文 + 全部有效 SU」无扩缩。
- **已审终结 blob**：ADR-X.28 `643d44bf`；README `7533b9e9`（提交前工作树核对）。

## oracle 链

1. **R1（收口补丁 v1）**：`判定: REJECT`，B1–B4 四组阻断：
   - B1：V28-1~V28-8 实未勾选（仍 `- [ ]`）而 SU/修订记录写成已勾选；SU `**状态**：` 与 `## Status` 首行竞争 `gen_adr_index` 状态源（改为 `**状态变更**：`）。
   - B2：缺 D7 双审 + consumer 证据链；`审查报告` 指针须指向真实含本次结论的已入库文件（新建本报告）；`docs_adr_revision_check.sh` 默认基线早于 ADR-X.28 新增 commit，需显式 `ADR_GOV_BASE=29c52789` 复跑。
   - B3：修订记录按 D5 六要素重写（Tier 2 / base commit `29c52789` / 依据含 SU 日期+小节 / 旧→新三组对照 / 语义基线声明覆盖新增 SU+修订记录 / 审查报告指针）。
   - B4：Metadata/SU 证据指针区分「入库主锚点」与「本地 gitignored 路径」；AC 映射写明「编号按序 1:1」+ V28-7 前置项在 `a9b3af8a` 落地（P0 基线减法口径）；分支表述改「原 tip（已清理）」，AC-5 附注指针。
2. **R2（闭合复审）**：B1/B3/B4 与 B2 的语义基线核对全部闭合 → `判定: APPROVE`（准予进入 critic；要求 critic 返回后落盘本报告并随批提交）。
3. **R3（critic 后增量确认，只核 SHOULD_FIX 修正 delta）**：ADR 相对 base 的 `--numstat` 仍为 `27/11`、README blob `7533b9e9` 未变；修正严格落在 `:15` / `:136` / `:144` 内部，语义基线声明继续成立；全文 `merge commit` 0 命中 → `判定: APPROVE`（SHOULD_FIX 闭合，无需再开 critic 轮）。

## critic 链（review_profile: arch）

- **原始结论**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER** · **1 SHOULD_FIX** · 0 NIT。
- 已核通过项：diff 范围与语义基线声明逐项吻合；D5 六要素齐（`ADR-GOV-01:65`）；D7 双审 + consumer 配对成立；状态源合规（v0.4 状态行行尾 `— Accepted`，SU `**状态变更**：` 不被 `STATUS_INLINE` 命中，`## Status Update` 标题不被 `STATUS_SECTION` 命中）；README Accepted 11→12 / Proposed 2→1 自洽；事实链与 ADR-X.26/27、GOV-01/02 无冲突。
- **SHOULD_FIX（已闭合）**：Metadata 关联 change 行 + SU 归档段的锚点事实措辞不准 ——
  1. `ebbb4392` 不在任何 ref 可达历史（`git log --all | grep -c ebbb4392` = 0；分支已随归档清理，仅本机 reflog 可达）⇒ 不能称「跨环境锚点 = 两个 commit」；
  2. `5e4a4900` 是单亲提交（`git cat-file -p` 父仅 `a9b3af8a`，phase3_archive 生成），非 merge commit。
  - 修正落点：`:15`（跨环境锚点仅 `5e4a4900`；`5e4a4900` 单亲；`ebbb4392` 仅本机 reflog）、`:136`（归档 commit 单亲非 merge；`ebbb4392` 仅本机 reflog）、`:144`（旧→新 ① 与基准依据同步标注）。主证据链不受影响（主证据 = 已入库 verify.md + `5e4a4900`）。

## consumer 证据（修正后实跑）

| 命令 | rc | 输出摘要 |
|---|---|---|
| `python3 scripts/docs/gen_adr_index.py --check` | 0 | `✓ 已同步(--check rc=0)` |
| `bash scripts/test/docs_adr_index_check.sh` | 0 | 通过 |
| `ADR_GOV_BASE=29c52789 bash scripts/test/docs_adr_revision_check.sh` | 0 | `✓ docs_adr_revision_check: 25 份 ADR-X* 通过（0 违规）` |
| `bash scripts/test/docs_adr_revision_check.sh`（默认基线） | 0 | 通过（默认基线早于 X.28 新增 commit，仅作兜底） |
| `bash scripts/test/docs_index_consistency_check.sh` | 0 | 通过 |
| `bash scripts/test/docs_sync_check.sh --strict` | 0 | 通过 |
| `python3 scripts/test/agents_md_lint.py --all --strict` | 0 | 通过 |
| `python3 scripts/test/adr_pointer_resolution_check.py` | 0 | 通过 |

- 语义核对：Context / Decision / Consequences / Alternatives 段与 base `29c52789` 逐字相同；Verification 8 行去行首勾选框后逐字相同（仅末尾追加 `---` 分隔）；`git diff 29c52789 -- docs/adr/ADR-X.27-...md` 为空；既有 `.rddf/reviews/ADR-X.28.md` 未改；`merge commit` 全文 0 命中；`git diff --stat 29c52789 -- docs/adr/` = ADR-X.28 `38 (+29/-13)` + README `4 (+2/-2)`。

## 结论

- oracle（R1 REJECT → R2 闭合 APPROVE → R3 增量 APPROVE）+ critic（ARCH 档 APPROVE_WITH_CONDITIONS，0 BLOCKER，唯一 SHOULD_FIX 已闭合）双审闭环。补丁定稿，随本报告与 README 同批提交。
- 审查者限制如实披露：oracle / critic 子会话的 shell 权限被拒，consumer 命令由主会话实跑（上表）；oracle 的锚点事实核对以 critic 的 `git cat-file -p` / `git log --all` 实测输出与主会话复测为准。
