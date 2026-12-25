# ADR-GOV-01 Verification 收口（V-GOV-2/4/5）双审记录

- 对象：`docs/adr/ADR-GOV-01-adr-factual-revision-policy.md`（Verification 段勾选 + 修订记录）+ `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`（X.23:89 行表述澄清）
- 日期：2026-12-25
- 依据：`ADR-GOV-01` D0/D2/D5/D7（Verification 禁区 ⇒ Tier 2 + 双审）；material 任务 4

## 改动
- `ADR-GOV-01`：`V-GOV-2` / `V-GOV-4` / `V-GOV-5` 三项 `[ ]→[x]`；追加 Tier 2 修订记录一条。**判据文本/决策正文/既有 SU 零改动**。
- 登记表：X.23:89 行 action/rationale 补注“旧串作为『原锚点→现路径』历史对照保留（非活指针）”；分类/状态不变。

## 证据（逐条对照判据）
- **V-GOV-2**：登记表 90 行（1 表头 + 90 数据），逐项分类齐全；活指针 51 行全部“已消解”（Tier 1a 42 + Tier 2 9）⇒ 活指针旧路径 == 0；历史引文旧路径保留，pre-rename `commit SHA`（`be17c172`）逐行登记于登记表 `evidence` 列（SU 行内按 D0 不改写）；豁免/改名记录亦同表登记 SHA。独立 grep 复核：现存 `include/tlm/` 命中均落在历史引文/豁免/改名记录/修订记录类内。
- **V-GOV-4**：X.16 `.hh` 行号锚点先经 Tier 1b 单 oracle（`a2a7a2cb`）；剩余 `.cc`/Decision 9 处与 Tier 2 第二批在 `7cd97bfa` 同轮完成 oracle+critic 双审（非严格“先小样双审→再批量”串行，已在修订记录披露）；其他 ADR 未做行号→符号批量改写；X.16 全部活引用锚点现已双审闭环（`adr-x-stocktaking-x16-anchor-review.md`）。
- **V-GOV-5**：X.1 小样先行双审通过（`d7bafa71`，`adr-x-stocktaking-tier2-x1-review.md`）；X.6/X.7/X.8 四字段横幅齐（X.1:8 / X.6:8 / X.7:8 / X.8:9），X.7/X.8 Remaining-Active 显式保留（`adr-x-stocktaking-tier2-x678-review.md`）。

## oracle（其他审查域 · 2 轮）
- R1 **REJECT**（2 阻断 + 1 中）：① V-GOV-2 判据文本被误改“历史引文→历史证据”且修订记录谎称判据零改动；② 依据仅写 Entry #586~#587 未覆盖 `4fdf54bd`/`7cd97bfa`；③ V-GOV-4 时序偏差未披露。→ 全部修正（判据原文恢复纯勾选；依据补全 commit+Entry 并注明待补登台账 Entry；时序如实披露；TSV X.23:89 澄清）。
- R2 **APPROVE**：3 项全部闭合。

## critic（profile: arch）—— `APPROVE` · 0 BLOCKER · `mergeable: yes` · `scope_exceeded: false`
- 勾选与判据原文一致；无超范围/无判据文本改动/无决策语义变更；D5 字段齐备且如实。NIT：修订记录单行偏长；报告指针本次落盘闭合。

## 机械检查
- `docs_adr_revision_check.sh` 0 违规（24 份）；`gen_adr_index --check` rc=0；`docs_adr_index_check` / `docs_sync --strict` 绿。（结构闸不覆盖 ADR-GOV-01，仅扫 ADR-X*，语义面由双审承担。）

## 状态
oracle R1 REJECT → R2 APPROVE；critic APPROVE ⇒ **V-GOV-2/4/5 勾选收口通过**（V-GOV-1/3/6 本条未触达，维持未勾选）。
