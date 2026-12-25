# ADR-X 存量重整 — Tier 2 小样（ADR-X.1 部分取代横幅）双审记录

- 对象：`docs/adr/ADR-X.1-transaction-id.md`（Tier 2 · 部分取代标记 · ADR-GOV-01 D3 / V-GOV-5 小样）
- 日期：2026-12-25
- 依据：`docs/adr/ADR-GOV-01-adr-factual-revision-policy.md` D3 / D5 / D7 / V-GOV-5

## 改动（diff）

- 顶部元数据块之后新增四字段结构化横幅：`**Superseded-By**: ADR-X.20 D2/D4` · `Scope`: §1 存储位置 + 传播方式 · `Remaining-Active`: 本文其余内容与 `## Status Update` 历史记录 · `Evidence`: `docs/adr/README.md` §6.1 + 2026-12-02 SU。
- `## 修订记录` 追加 Tier 2 条目（base commit `d53690a9`；依据；审查报告；决策语义零变）。
- 既有正文 / 示例 / 既有 `## Status Update` 原文零改动。
- 落点适配：X.1 为旧式结构（无 `## Metadata` / `## Context`）⇒ 横幅置于顶部元数据块之后（已在修订记录说明）。

## oracle（审查模式 · 其他审查）

**判定: APPROVE**：
- Scope 准确（仅「存储位置 + 传播方式」两项，与 `ADR-GOV-01` D3 对 X.1 的限定、`ADR-X.20` 取代表逐项一致；未多标/漏标）。
- Remaining-Active 准确（保留未被取代的决策与历史记录，未把 X.1 标为整体失效）。
- 取代链一致且已生效（X.20 已 Accepted；`include/core/packet.hh:95-120` 证实旧传播/同步退役）。
- diff 仅新增横幅 + Tier 2 记录；既有 SU 零改动。
- 非阻断建议：不扩大 Scope 到「ID 来源」；双审报告落盘后再完成 V-GOV-5。

## critic（profile: arch）

**结论：APPROVE** · `mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX。
- NIT：Scope 未列「ID 来源（上游分配）」—— 与四份权威源（X.20 取代表 / X.1 2026-12-02 SU / ADR-GOV-01 D3 / README §6.1 摘要）一致，属继承粒度，不由本 diff 引入；收紧须同步四处权威源。
- 验证建议：`README §6.1`、X.1 横幅、X.20 取代表三处一致；索引闸复跑。

## 机械检查

- `docs_adr_revision_check.sh`：24 份 ADR-X*，0 违规。
- `gen_adr_index.py --check` rc=0 · `docs_adr_index_check.sh` ✅ · `docs_sync_check.sh --strict` ✅。

## 状态

oracle APPROVE + critic APPROVE（0 BLOCKER）⇒ `ADR-X.1` Tier 2 小样通过（V-GOV-5 的 X.1 部分完成；X.6/X.7/X.8 横幅待后续批次）。
