# 架构文档审计 — 首轮 findings 复核与处置（2026-12-24）

> **背景**：首轮架构文档审计（2026-12-24 会话 `ses_d59e5e8a4ffeN7HMDU4pwrDpzm`）的未修 findings **未落盘文件**，仅存于会话历史 ⇒ 由交接会话按用户授权重跑复核并落盘（防再丢失）。
> **用户授权**：2026-12-24 选「授权全量处理」（先重跑审计确认 finding 仍成立，再按角色面处置）。
> **复核日期**：2026-12-24 · **角色**：builder（索引同步面）；决策/签发面 = architect（见各条处置）。

---

## 逐条复核（首轮 5 findings）

| # | 首轮 finding | 复核结论 | 证据（2026-12-24 实测） | 处置 |
|---|---|---|---|---|
| ① | 11 份 📋 提案 ADR 被 366 处引用（引用面未随状态收敛） | **仍成立**（量化口径略有漂移） | `docs/adr/README.md` §1：DGPU 系列 📋 提案 10（ADR-DGPU-01~10）+ X 系列 📋 提案 1（ADR-X.12）= 11 份。引用量：`docs/` 内（排除 `docs/adr/`）= **231** 处；`docs+include+src+test+AGENTS.md+README.md` = **561** 处；含 `.rddf/` = **1070** 处（逐 id 计数：DGPU-08 301 / DGPU-10 166 / DGPU-05 145 / DGPU-06 143 / DGPU-09 79 / DGPU-07 74 / DGPU-01 43 / X.12 39 / DGPU-02 36 / DGPU-03 32 / DGPU-04 12）。首轮「366」无法精确复现（扫描口径/文档漂移）；其中 `AGENTS.md` KEY INVARIANTS 把 ADR-DGPU-05~09 当已实施契约引用，状态 📋 与引用面不一致仍成立 | ⛔ **未动** — 改 ADR 状态 = 已决/签发 = architect 面（需用户裁决是否签发/更新状态） |
| ② | CEP 宪章三件套未签发 | **仍成立** | `docs/adr/README.md` §1：CEP 起草中 3 份 = `ADR-CEP-00`（治理宪章）/ `ADR-CEP-00A`（真源章节锚点表）/ `ADR-CEP-NUMBER-MAP`；`ADR-CEP-00:3` / `00A:3` 状态行 = `🟡 起草中(v0.6)`；而 `AGENTS.md` 要求「引用任何 CEP 章节前必查 ADR-CEP-00A」 | ⛔ **未动** — 签发 = architect 决策（需用户裁决） |
| ③ | `docs/designs/dgpu-board/architecture.md` 状态 📋 与 `docs/architecture/README.md` ✅ 矛盾 | **成立，但矛盾对象修正** | 实测 `docs/designs/dgpu-board/architecture.md:5` = `📋 提案 (基于 v1.0 审查报告重构)`；与之矛盾的是 `docs/designs/dgpu-board/README.md:3` = `✅ v2.0 设计已通过 Oracle 二轮复审`（`docs/architecture/README.md` 仅 :95 迁移行，无状态列）⇒ 首轮写的「docs/architecture/README.md ✅」实为其引用；矛盾本身仍成立 | ⛔ **未动** — 文档状态判定 = architect 面（需用户裁决以哪一侧为准） |
| ④ | ADR 取代链未进 `docs/adr/ADR-X-SUMMARY.md` §6 | **成立，位置修正** | `ADR-X-SUMMARY.md` 无编号 §6；取代链在其「被取代于」列已有（X.1/6/7/8 → X.20）。真正缺口在 `docs/adr/README.md` §6「归档与取代」—— 只列已归档、未列活跃取代链（X.1/6/7/8 → X.20；依据 `ADR-X.1/6/7/8` 各自 `## Status Update` 2026-12-02 / 2026-12-16） | ✅ **已修**：`docs/adr/README.md` §6 新增「6.1 本仓内已被取代（Active 取代链）」表（索引同步，builder 面） |
| ⑤ | `ADR-088` 为跨仓 ADR 未标注 | **仍成立** | `ADR-088` 正文不在本仓 `docs/adr/`（属 UsrLinuxEmu/Hub 仓），`docs/` 内出现 **70** 处；`docs/adr/README.md` 原仅在归档表提过 ArchForge 的 ADR-SOC-*，无 ADR-088 跨仓登记 | ✅ **已修**：`docs/adr/README.md` §6 新增「6.2 跨仓 ADR（不在本仓 docs/adr/，仅引用）」表（ADR-088 → UsrLinuxEmu；ADR-SOC-01~27 → ArchForge） |

---

## 待用户裁决（①②③ · architect 面）

| # | 需裁决 | 候选 |
|---|---|---|
| ① | 11 份 📋 提案 ADR 是否签发/更新状态（DGPU-01~10 + X.12） | A. 对已实施者（DGPU-05~09 等）签发转 Accepted/已实施并更新索引；B. 维持 📋 但在引用面加注「提案」；C. 维持现状 |
| ② | CEP 宪章三件套是否签发 | A. 转已签发（architect 走 oracle→critic）；B. 维持起草中但放宽「必查 00A」依赖的措辞 |
| ③ | dgpu-board 状态以哪侧为准 | A. `architecture.md` 📋 → ✅（与 README 一致）；B. README ✅ → 📋；C. 两者统一为其它表述 |

> 以上三项均属 architect 决策内容面（builder ⛔ 单方面改 ADR 决策/状态）⇒ 需用户切 `architect` 角色后处理（或明确授权后由 architect 面处理）。

---

## 用户裁决与执行（2026-12-24）

| # | 用户裁决 | 执行 |
|---|---|---|
| ① | **移入归档 + 登记 backlog 后续再处理** → 确认全量执行（移文件 + 修链接/索引） | ✅ 已执行：11 份（DGPU-01~10 + X.12）`git mv` → `docs-archived/adr/`；`docs-archived/adr/README.md` 归档清单 +11 行；`docs/adr/README.md` 生成区间重生成（74→63）且 §6.3 登记；外部 markdown 链接 52 处改指归档路径（含 5 份在役 ADR 正文路径，未改决策文字）；`docs/README.md` §3.1 adr 行 → 63；`AGENTS.md` 65→63 + KEY ADR 路径标注已归档；`include/tlm/pcie/AGENTS.md:44` 标注已归档；`docs_sync_check.sh` VIRTUAL_PATHS 补登 11 条旧路径。backlog 登记见 `.rddf/improvement-suggestions.md` 2026-12-24 节（`cpptlm-arch-doc-proposal-adr-convergence`） |
| ② | **维持现状** | 仅记录（CEP-00 / 00A / NUMBER-MAP 保持 🟡 起草中） |
| ③ | **登记 backlog 后续再处理** | backlog 登记见 `.rddf/improvement-suggestions.md` 2026-12-24 节（`cpptlm-dgpu-board-status-conflict`） |

- 验后闸：`docs_adr_index_check` / `docs_index_consistency_check` / `markdown_link_check --strict` / `docs_sync_check --strict` 全绿（63 份 ADR）。
