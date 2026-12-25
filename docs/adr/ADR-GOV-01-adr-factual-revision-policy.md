# ADR-GOV-01: ADR 正文的分层修订策略（事实性修订可直接改正文）

## Status

Accepted — 2026-12-25（规则先行 · oracle 2 轮〔首轮 REJECT 5 类 finding → 修订后复审 APPROVE〕→ critic 1 轮 APPROVE_WITH_CONDITIONS〔0 BLOCKER · 2 SHOULD_FIX 已处置 · 2 NITS 已采纳〕；user 指令允许修订 ADR 正文；审稿报告 `.rddf/reviews/ADR-GOV-01.md`）

## Metadata

- **Author**: architect
- **Date**: 2026-12-25
- **Parent**: 无（修订 `docs/adr/README.md` §6「ADR 不可变」纪律；⛔ 不改变任何既有 ADR 的决策语义）
- **关联 change**: `backlog: adr-x-stocktaking`（ADR-X 存量重整；本 ADR 为其规则前置）
- **AC 映射**: 见 `## Verification`（V-GOV-1 ~ V-GOV-6）；台账 Entry 随落地登记
- **审稿记录**: `.rddf/reviews/ADR-GOV-01.md`（oracle → critic）
- **范围外**: ⛔ 不改 `ADR-CEP-*` 的冻结正文（本版不适用，见 D1）· ⛔ 不改任何既有 ADR 的**决策语义** · ⛔ 不改 `README §7 抽取契约` · ⛔ 不改 `docs-archived/adr/` 归档规则

---

## Context（背景与问题）

### 事实基础

| # | 事实 | 证据 |
|---|---|---|
| F-1 | 现行纪律：ADR「签发后不改正文」，变更只追加 `## Status Update` | `docs/adr/README.md:3`、§6 · 根 `AGENTS.md:294/330/350` · `docs/README.md:118` |
| F-2 | 改名 `include/tlm/` → `include/tlm_legacy/`（2026-12-25 · Entry #584）后，13 份 `ADR-X*` 正文仍含旧 `include/tlm/` 路径 **73 处 / 48 行**（全仓 `docs/adr/ADR-*.md` 范围：44 份 / 345 处，本版范围外另跟进） | `grep -rn 'include/tlm/' docs/adr/ADR-X*.md` |
| F-3 | 行号锚点已漂移：例 `ADR-X.16` 引 `router_tlm.hh:277`（现为 `node_x_`）、`:298`（现为注释） | `include/tlm_legacy/router_tlm.hh` 实测 |
| F-4 | 状态 / Metadata 过期：`ADR-X.17` 的 `## Status` 仍 `Proposed`、Metadata 仍 `backlog: …待立项`，而 change 已于 2026-11-17 实施归档，11-18/19 又有批量迁移；其渐进迁移与残留项仍在案（非「全量已实施」） | `openspec/changes/archive/2026-11-17-cpptlm-module-param-read-declares/` · `ADR-X.17:21,277-289` |
| F-5 | 已批准 SU 的**决策口径**未回写正文：`ADR-X.22` / `X.24` 的冻结头 5→4 路径集（SU 明写 `supersede`，改变有效 SHALL 集）；`ADR-X.18` / `X.20` 的 `X.25` 扩展 | `ADR-X.22:537-540` · `ADR-X.24:283-286` · `ADR-X.18:260-264` |
| F-6 | 被取代决策的正文仍写得像现行：`X.1` / `X.6` / `X.7` / `X.8` 有部分被 `ADR-X.20` 取代（`g_sub_tid` / `TLMModule` 已 0 命中；`packet.hh:111` 明注不再自动创建 `TransactionContextExt`）；其中 `X.8 §3` 标识语义、`X.7` 生命周期钩子**仍有效/别归** | `docs/adr/README.md:133-136` · `ADR-X.7:387-388` · `ADR-X.8:625-631` |
| F-7 | `ADR-CEP-*` 全部在 CEP 冻结面 hash 管辖区；CEP 另有「既有行零行数变化」的就地澄清纪律 + `(file,line,symbol)` 机器锚点 | `scripts/test/cep_freeze_check.sh:45-48` · `ADR-CEP-00A:238-259` · `scripts/test/cep_archforge_alignment_check.sh:75-92` |
| F-8 | 阅读面以正文优先于 SU ⇒ 正文过时 = 误导读者；仅追加 SU 不消除分裂 | 结构性观察 |

### 问题

在不牺牲「决策可追溯」的前提下，如何清理 ADR 正文的事实性债务？

---

## Decision

采用**受约束的三层修订（Tier 1 / 2 / 3）**，首版只适用于 **`ADR-X` 系列**，把「事实勘误」与「决策演化」严格分开。

- **D0 · 语义基线**：「有效语义」= 正文 + 全部有效 SU（`docs/adr/README.md` §6.1 取代链；多 SU 以最新为准）。任何修订不得改变有效语义。既有 SU **永久 append-only，只增不改**。
- **D1 · 适用范围（首版）**：仅 `docs/adr/ADR-X*.md`（含 `ADR-X-SUMMARY.md`）中**非冻结、非机器锚定**的正文。
  - ⛔ `ADR-CEP-*` 本版**不适用**：其在 CEP 冻结面 + CEP-00A/07 行数不变纪律 + `(file,line,symbol)` 机器锚点之下 ⇒ 继续「不可变 + SU」，需要时走「生成式有效视图」另案；若要扩到 CEP，须另立 ADR 并同步冻结清单 / CEP-00A / 07 号 / 相关 spec / 锚点消费者。
- **D2 · Tier 1 · 事实勘误（可直接改正文）**
  - **1a 无审**：活引用的旧路径 → 新路径（**不含**历史证据引文）、失效链接修复、日期 / 错字、索引重生成。
  - **1b 单 oracle**：Metadata / 关联 change / AC 映射 / 审稿指针；`file:line` → 符号锚点（活引用）；`## Status` 状态行按 `README §7` 词表校正（仅当它与有效语义一致）；非规范性事实陈述。
  - **禁区（⛔）**：`Decision` / `Verification` / invariant / 冻结清单 / **被测试或脚本读取的文本** ⇒ 即使只改一个路径也须双审 + 跑对应 consumer；Tier 1a **不得**用于规范性判据或机器消费文本；**历史证据引用**保留「commit SHA + 旧路径:行号」并标历史引文，不得批量改写。
  - **SU 决策合并永不进 Tier 1**：凡 SU 含 `supersede` / 义务 / 范围 / 判据变化 ⇒ 走 Tier 2。
- **D3 · Tier 2 · 决策演化（须 oracle + critic 双审）**
  - (a) 新增 / 改变决策 ⇒ 仍须**新 ADR** 走取代流程；
  - (b) **已批准 SU 的决策口径回写正文**（consolidation）⇒ 双审 + 记录「原正文语义 → 当前有效语义 → 回写后语义」等价性；不得改 SU 原文；
  - 被取代 / 扩展标记必须是**四字段结构化横幅**（禁止无范围横幅；**禁止写入 `## Status`** 以保 §7 词汇封闭）：
    `> ⚠️ **Superseded-By**: ... · **Scope**: ... · **Remaining-Active**: ... · **Evidence**: <SU 日期/小节 或 §6.1 行>`
    落点固定 = **紧随 `## Metadata` 之后、`## Context` 之前**（便于人工/脚本扫描）。
  - 「扩展（Extension）」与「取代（Supersede）」分列；**扩展不得把原 ADR 标为历史**。
  - 首版 Tier 2 范围清单（逐条给 Scope，⛔ 不得整篇横幅）：
    - `X.1`：仅 SU 点名的存储位置 + 传播方式（`ADR-X.20` D2/D4）；
    - `X.6`：SU 点名的**三项**（存储位置 / 回退 / 完整上下文，`ADR-X.20` D2/D4）；其 `g_sub_tid` 子事务 id 仅记为该 SU 的「并存登记 → 退役」项，裁决主体见 `X.7` SU（⛔ 不并入 X.6 横幅的 Superseded-By 范围）；
    - `X.7`：仅 `g_sub_tid` 身份空间（`ADR-X.20` D2）；交易生命周期钩子**不得**标归 `ADR-X.20`（归 `ADR-X.19`）；
    - `X.8`：仅 Bundle 载体等被取代部分（`ADR-X.20` D9）；`§3` 标识语义为 **Remaining-Active**。
- **D4 · Tier 3 · 废弃 / 归档**：Tier 2 后仍无价值者，须**用户显式裁决**才移入 `docs-archived/adr/`（沿用 `ADR-X.19` 一次性例外先例，⛔ 不自动泛化）。
- **D5 · 每篇修订记录（required）**：改正文的 ADR（**含 Tier 1a**）须在既有记录区追加（`ADR-X.17` 用其 `## 变更记录`；其余用 `## 修订记录`；⛔ 不新开同名第二节）——字段：**Tier** / base commit / 依据（精确 SU 日期+小节 或 Entry）/ 旧→新摘要 / 审查报告 / 语义比较基线声明。
- **D6 · 规则同步前置（先于首批正文修订）**：根 `AGENTS.md`（4 处）、`docs/README.md`、`docs/adr/README.md`、`docs/designs/README.md` 的「ADR 不可变」表述须对齐本 ADR 的例外条款。architect 写集内：`docs/adr/README.md`、`docs/designs/README.md`；根 `AGENTS.md` + `docs/README.md` 属 **builder 写集**（由 builder 承接）。
- **D7 · 审查配对按内容区域 + consumer 决定（⛔ 不只看 diff 形态）**：普通叙述 / Metadata → 单 oracle；`Decision` / `Verification` / 冻结清单 / 被脚本读取 → 双审 + 跑对应 consumer。语义等价最终由审查承担，⛔ 不宣称机械闸可判定语义。

---

## 选项对比表

| 方案 | 结论 | 理由 |
|---|---|---|
| A 维持完全不可变，仅追加 SU | 对 CEP 保留；对 X **否决** | 对 X 会持续分裂（F-2~F-6）；对 CEP 有冻结/锚点收益，不应一刀切否决 |
| **B 受约束分层修订（本 ADR）** | **采纳（首版仅 X 系列）** | 事实债可清 + 决策可追溯（修订记录 + 原决策摘要 + 取代链）；保留 CEP 专门纪律 |
| C 完全放开正文可改 | 否决 | 无法区分勘误 / SU 合并 / 决策反转，破坏审计链 |
| D 只改索引（README / SUMMARY）不改正文 | 否决 | 索引只能摘要，正文仍误导；`ADR-X-SUMMARY` 已多次滞后 |
| E 全部 ADR 保持不可变真源 + 另生成「有效视图」 | 对 CEP 采纳；对 X 作为长期候选 | 对 CEP 保住 hash/锚点；对 X 仍需正文修订才能止债，故首版用 B、长期可叠 E |

---

## 后果 / 代价

- **正面**：X 系列正文恢复现行真源；减少 SU 与正文矛盾；CEP 的冻结/锚点稳定不受影响。
- **负面**：每篇需维护修订记录；X 系列正文模型变为「签发 + 受控修订」；需新增结构闸与全量分类清单。
- **风险**：① 把 Tier 2 当 Tier 1 偷改决策 ⇒ 靠 D2 禁区 + D7 审查配对 + 结构闸兜底；② `README §7.1` 状态源行被改坏 ⇒ `gen_adr_index --check`；③ 误标取代范围（如 X.7 钩子归 X.20）⇒ D3 四字段横幅 + 逐条 Scope 清单；④ 规范文档未先同步 ⇒ D6 前置。
- **回滚**：revert 本 ADR 及相关修订 commit；历史仍可经 git 恢复。

---

## Verification（前瞻可勾选判据）

- [ ] **V-GOV-1（规则落盘）**：本 ADR 转 Accepted；`docs/adr/README.md` §6、`docs/designs/README.md` 增分层修订条款并引用本 ADR；根 `AGENTS.md` / `docs/README.md` 同批或先行同步（builder 写集，**前置**）。
- [x] **V-GOV-2（全量旧路径分类清单）**：`.rddf/reviews/adr-x-stocktaking-path-registry.tsv` 对 ADR-X* 的 73 处旧路径逐项分类（`活指针 / 历史引文 / 改名记录 / 豁免`）；修订后 `活指针` 旧路径 == 0；历史引文保留旧路径 + `commit SHA` 标注（⛔ 以整行 `grep -v` 或抽检代替）。
- [ ] **V-GOV-3（结构闸 + 反向 fixture）**：`scripts/test/docs_adr_revision_check.sh`（builder 实施）对 5 类违例必红：缺修订记录（含 Tier 1a）/ 擅改既有 SU / 决策 SU 误入 Tier 1 / Superseded-By 横幅缺 Scope / Tier 1a 触达被脚本或测试读取的文本或规范性判据。
- [x] **V-GOV-4（锚点口径）**：活引用改「路径 + 符号锚点」；历史证据保留 `commit SHA + 旧行号`；先以 `ADR-X.16` 为小样双审通过再批量。
- [x] **V-GOV-5（Tier 2 小样）**：先以 `ADR-X.1` 的部分取代小样双审通过；四字段横幅齐；`X.7` / `X.8` 的 Remaining-Active 显式保留。
- [ ] **V-GOV-6（X.17 状态裁定）**：`ADR-X.17` 的 Status / Metadata 校正带**覆盖范围**（已迁移类型 vs 未闭合项），并注明「change 归档 ≠ ADR 全量已实施」。

## 修订记录

- **2026-12-25 · Tier 2 · Verification 收口（V-GOV-2/4/5 勾选）**：勾选 `V-GOV-2` / `V-GOV-4` / `V-GOV-5`（`[ ]` → `[x]`）；其余 `V-GOV-1/3/6` **本条不触达**。base commit `7cd97bfa`；依据 = Entry #586（规则/D6/闸，`d53690a9`/`ae219772`）+ Entry #587（Tier 1a/1b + X.1 小样，`a2a7a2cb`/`d7bafa71`）+ commit `4fdf54bd`（X.6/X.7/X.8 横幅，Tier 2；台账 Entry 待 builder 补登）+ commit `7cd97bfa`（Tier 2 第二批 + X.16 锚点 + 登记表扩至 90 行；台账 Entry 待 builder 补登）+ `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`（90 行；活指针 51/51 已消解 → `活指针` 旧路径 == 0；历史引文旧路径保留，pre-rename `commit SHA`（`be17c172`）逐行登记于登记表 `evidence` 列；豁免/改名记录亦同表登记 SHA；SU 行内按 D0 不改写）+ `.rddf/reviews/adr-x-stocktaking-tier1a-tier1b-review.md`（oracle APPROVE）+ `.rddf/reviews/adr-x-stocktaking-tier2-x1-review.md`（oracle+critic APPROVE）+ `.rddf/reviews/adr-x-stocktaking-tier2-x678-review.md`（oracle 2 轮+critic APPROVE）+ `.rddf/reviews/adr-x-stocktaking-x16-anchor-review.md`（oracle 2 轮+critic APPROVE_WITH_CONDITIONS，SHOULD_FIX 已处置）+ `.rddf/reviews/adr-x-stocktaking-tier2-round2-review.md`（oracle 3 轮+critic APPROVE_WITH_CONDITIONS，SHOULD_FIX 已处置）。V-GOV-4 时序如实说明：X.16 `.hh` 行号锚点先经 Tier 1b 单 oracle（`a2a7a2cb`）；剩余 `.cc`/Decision 9 处与 Tier 2 第二批在 `7cd97bfa` 同轮完成 oracle+critic 双审（非严格“先小样双审→再批量”串行）；其他 ADR 未做行号→符号批量改写，X.16 全部活引用锚点现已双审闭环。审查报告 = 本轮 oracle+critic（见 `.rddf/reviews/adr-gov-01-vgov-closeout-review.md`）。语义比较基线声明 = **仅变更 Verification 勾选状态**（3 项 `[ ]→[x]`），判据文本/决策正文/既有 SU 零改动，语义无扩缩。
