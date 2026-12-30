# cpptlm-cep-spec-requirement-split — 验收报告

- **change**：`cpptlm-cep-spec-requirement-split`（2026-12-31 归档）
- **决策/提案**：`openspec/changes/archive/2026-12-31-cpptlm-cep-spec-requirement-split/proposal.md` AC-1~AC-8
- **实现分支**：`openspec/cpptlm-cep-spec-requirement-split`（tip `064e4e41e4aed86d38301d384295d28dbe880ad0`）；归档合并 commit `40e02d21`
- **verdict cache**：`.rddf/state/verifier/.ac-verdict-cpptlm-cep-spec-requirement-split.json`（`verification_state = passed`，`failed_acs = []`；`ac_fingerprint = f714e7d04fa7e626e831acefc6f4ea8719916a6637b4314e702c0a6a5ee7b017`）
- **已用轮次**：1（首次通过，无回环）

## 判据来源与顺序

1. proposal `## Acceptance`（AC-1~AC-8）
2. 编译/静态检查 → 单测/闸 → 集成（ctest 全量对账）→ 边界与错误路径（反向 fixture）→ 遗留清扫

## 逐条判定（全部 pass）

| AC | 判定 | 证据摘要 |
|---|---|---|
| AC-1（2 份 spec Requirement 正文 ≤500） | pass | `openspec validate cep-channel-dependency-gate --strict` / `cep-core-contracts --strict` 均 valid；正文长度（`extractRequirementBody` 口径）505→**124**、511→**193** |
| AC-2（ctest `cep_spec_strict_check` Passed + 毒化反查绿） | pass | `ctest --test-dir build -R cep_spec_strict_check` → Passed（13.59s）；脚本输出：cep-* 55 份 valid、覆盖对账 152/55、毒化 A（Purpose 占位）/B（Requirement >500）均 `invalid_ids` 恰好 +1 归因精确、仓内零改动 |
| AC-3（SHALL/MUST 规范化行集合逐条等价） | pass | base `2128c2b4` vs HEAD 抽取全部 SHALL/MUST 行规范化文本：两 spec 集合差集为空（无新增、无丢失） |
| AC-4（场景总数不减少） | pass | `#### Scenario:` 行数：`cep-channel-dependency-gate` 9→10；`cep-core-contracts` 52→53（目标 requirement 9→10 / 4→5） |
| AC-5（闸脚本判据零变更） | pass | `git diff --name-only 2128c2b4..HEAD -- scripts/test/` = 0 文件（`cep_spec_purpose_batch1/3_check.py` 零 diff，无阈值/判据变更） |
| AC-6（ADR 零 diff） | pass | `git diff --name-only 2128c2b4..HEAD \| grep -c 'docs/adr/'` = 0 |
| AC-7（ctest 无回归） | pass | 最终树 6 门禁 ctest 6/6 Passed（`cep_docs_sync_check`/`rddf_stage_gate`/`cep_spec_strict_check`/`cep_gate_selftest`/`cep_registry_baseline_check`/`cep_freeze_check`）；全量 ctest（1-182 + 183-238 两段）修复后失败集 = `{cep_full_green_run_check}`（既存 config sha 漂移，基线 7 条之一）⊆ 修复前 7 条；parity 3 项 Skipped（缺 python 依赖）；其余 227+ 项 Passed |
| AC-8（`openspec validate --changes --strict` valid） | pass | rc=0：`✓ cpptlm-adr-ref-convergence-spec` + `✓ cpptlm-cep-spec-requirement-split`（2 passed, 0 failed） |

## 失败项与路由

无。

## 遗留清扫

- 新增源/文档：无 TODO/FIXME 残留；无新增 `.disabled`；无新增 `scripts/test/*.sh`；无 tracked 临时探针。
- 变更范围外文件：`docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json` 仅 2 件 hash + `authorized_by`/`frozen_at`/`frozen_at_commit` 元数据（授权 Entry #596）；KPI 活口径 7 处 + registry §0.1（占槽 Entry #597 / 释放 Entry #598）。
- worktree 与分支已由归档脚本清理；main 上 P0/P1 未跟踪副本已移至 `/tmp/opencode/stale-main-artifacts-split/`（未删除）。

## 归档后说明

- 归档件位于 `openspec/changes/archive/2026-12-31-cpptlm-cep-spec-requirement-split/`（按 `.gitignore` 不入库）。
- 本 change 不改任何 ADR / 生产代码；`cep_freeze_check` 无参 rc=0（105 产物一致，provenance 对 `f2b029d4` 通过）。
