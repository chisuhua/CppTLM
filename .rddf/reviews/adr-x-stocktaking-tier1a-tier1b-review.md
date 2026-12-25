# ADR-X 存量重整 — Tier 1a / 1b 事实勘误审稿记录

- 对象：`docs/adr/ADR-X*` 的 Tier 1a（无审 · 路径）+ Tier 1b（单 oracle · 锚点/状态/Metadata）
- 日期：2026-12-25
- 依据：`docs/adr/ADR-GOV-01-adr-factual-revision-policy.md` D2 / D5 / V-GOV-4 / V-GOV-6
- 登记表：`.rddf/reviews/adr-x-stocktaking-path-registry.tsv`（73 处：活指针 51 / 历史引文 12 / 豁免 9 / 改名记录 1）

## Tier 1a（无审 · 事实路径勘误）

- 11 份 ADR-X*（X.1 / X.7 / X.13 / X.16 / X.17 / X.18 / X.20 / X.22 / X.23 / X.24 / X.25）的**非 Decision / Verification 段**：活引用 `include/tlm/` → `include/tlm_legacy/`，共 42 处；各追加 `## 修订记录`（X.17 复用 `## 变更记录` 行 1.7）。
- `ADR-X-SUMMARY.md`：`:431` 路径更新 + v9.0→v9.1 + `## 修订记录`（可变汇总文档）。
- 未触碰：Decision/Verification 段旧路径（9 处，留 Tier 2）· 既有 SU 历史引文（12 处，append-only 保留）· 正文自认笔误/假绿路径（9 处，豁免不复活）。
- 决策语义零变（仅路径前缀替换）。

## Tier 1b（单 oracle 审 · APPROVE）

审查对象：`ADR-X.16`（行号→符号锚点）· `ADR-X.17`（Status/Metadata 事实校正）· `ADR-X-SUMMARY` 的 X.17 状态格 · 索引重生成。

oracle **判定: APPROVE**（审查域: 其他审查）：
- `X.16` 符号锚点均与现行代码一致：`BUFFER_DEPTH`（`router_tlm.hh:143`）、`reverse_port`（`:245-254`）、`downstream_credits_`（`:299-309`）、`credit_timeout_` / `credit_safety_reset`（`:335-337` / `src/tlm/router_tlm.cc:570-572`）、`net_resp_in_`（`cohif_nic.hh:130-135`）、`handle_net_ingress`（`:279-298`）。
- `X.17` 改为「部分实施」有充分事实依据、无反证：首轮 change T0~T7 完成归档；后续两个 change 已验收归档；审稿报告已落盘；仍有未闭合项（`derive_expr` / 跨参数约束 / `vc_count` / JSON 规则面归宿），不能升「已实施」，维持 `Proposed` 与事实不符。
- diff 未触达 X.16/X.17 的 `Decision` / `Verification`，未改既有 SU 原文，未改变决策/义务/判据。

非阻断提示（另批 backlog）：`X.16` 仍有 `.cc` 行号债务（如 `src/tlm/router_tlm.cc:503-506` 已漂移到 `has_credit`/`consume_credit`，`credit_safety_reset` 现 `:570-572`），本轮不扩大范围，另起事实勘误批次。

## 机械检查结果

- `docs_adr_revision_check.sh`：24 份 ADR-X*，0 违规（5 类违例自测 8/8）
- `gen_adr_index.py --check` rc=0 · `docs_adr_index_check.sh` ✅（63 份，X.17 = 🟡 部分实施）
- `docs_sync_check.sh --strict` ✅ · `agents_md_lint.py --all --strict` ✅
- 剩余旧路径（ADR-X*）：13 行 = 历史引文（SU）· 豁免（bogus）· Tier 2 待处理（Decision/Verification 9 处）
