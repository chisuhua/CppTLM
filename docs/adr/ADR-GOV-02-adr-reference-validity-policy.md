# ADR-GOV-02: ADR 引用有效性口径（归档件解析 · 未签发提案不复活 · 载体边界）

## Status

Accepted — 2026-12-27（用户确认接受；治理面 oracle→critic 双审闭环见 `.rddf/reviews/ADR-GOV-02.md`）

## Metadata

- **Author**: architect
- **Date**: 2026-12-27
- **Parent**: 无（补 `ADR-GOV-01` D1 留下的「CEP 需另立 ADR」空位；⛔ 不改变任何既有 ADR 的决策语义与效力）
- **关联 change**: `backlog: cpptlm-arch-doc-proposal-adr-convergence`（引用面收敛的实施 change 尚未立项；本 ADR 为其规则前置）
- **AC 映射**: 见 `## Verification`（V-GOV2-1 ~ V-GOV2-6）
- **审稿记录**: `.rddf/reviews/ADR-GOV-02.md`（oracle → critic）
- **范围外**: ⛔ 不改任何既有 ADR 的正文（`ADR-CEP-*` 属 CEP 冻结面 + 机器锚定，`ADR-GOV-01` D1 明文不适用）· ⛔ 不复活任何未签发提案 · ⛔ 不改写历史快照 · ⛔ 不改 `ADR-088`（Hub 仓，本仓无正文）

---

## Context（背景与问题）

### 事实基础（2026-12-27 实测）

| # | 事实 | 证据 |
|---|---|---|
| F-1 | `ADR-X.1-transaction-id.md` 已于 2026-12-25 由用户显式裁决按 Tier 3 归档 → `docs-archived/adr/`；其存储/传播机制已被 `ADR-X.20` D2/D4 部分取代 | `docs/adr/README.md:153` · `docs-archived/adr/README.md:27` |
| F-2 | **4 份 `ADR-CEP-*` 的 7 处**仍引用 `ADR-X.1-transaction-id.md`（含 1 处显式路径 `docs/adr/ADR-X.1-transaction-id.md`）⇒ 按 `ADR-CEP-00A` §4 自订规则「章节不存在 = 伪引，禁止引用」，该指针**已成伪引** | `ADR-CEP-00:219` · `ADR-CEP-00A:145` · `ADR-CEP-02:153/188/203` · `ADR-CEP-05:160/257` |
| F-3 | `ADR-CEP-00A` §3.7 指向的机制本身（`Packet::stream_id` + `TransactionContextExt` 双层同步）**已被 `ADR-X.20` 取代**（静默回退取消 + `TransactionContextExt` 身份职责退役）⇒ 该指针不仅路径失效，**语义也已过时** | `ADR-CEP-00A:145-150` · `ADR-X.6` 2026-12-02 SU · `include/core/packet.hh:100-120` |
| F-4 | `ADR-DGPU-01 ~ ADR-DGPU-10`（10 份）+ `ADR-X.12` 是 **📋 未签发提案**（非已签发决策），2026-12-24 经用户裁决移入 `docs-archived/adr/` | `docs/adr/README.md:151` · `docs-archived/adr/README.md:19,25` |
| F-5 | 11 份归档提案在**现役载体**（II 类 + I 类）的引用面：**按名引用 355 处** + **显式旧路径 24 处** = 379 处；另有 **445 处**落在 III 类历史快照（⛔ 不改写）。全仓合计 824 处 | `.rddf/reviews/adr-reference-registry-2026-12-27.tsv`（逐条登记，机械生成） |
| F-6 | 载体分布（活载体 379 处）：`docs/architecture/`+`docs/designs/` 109 · 现役 ADR 正文 84（其中 `ADR-CEP-*` 冻结面 10）· `openspec/specs/` 39 · 代码注释 37 · 台账 25 · improvement 27 · `AGENTS.md`/`docs/pcie/`/`docs/REPO-MAP.md` 24 · 脚本/测试 23 · 调研 1 —— **台账原记录未列「代码注释」「现役 spec」「脚本」三类载体** | 同上（按 `carrier_kind` 汇总） |
| F-7 | 「23 ABI 冻结」的**真实来源**是 `ADR-088` §D5（**Hub 仓 UsrLinuxEmu**，本仓无该文件正文，`docs/adr/README.md:141` 已登记）；但仓内多处把它 per **未签发**的 `ADR-DGPU-08` 引用（含代码注释） | `docs/adr/README.md:141` · `include/tlm_legacy/cep/collective_plane.hh:24` · `include/tlm_legacy/cluster/soc_internal_noc.hh:21` |
| F-8 | `ADR-GOV-01` D1 已为 `ADR-CEP-*` 预留处置通道：「继续『不可变 + SU』，需要时走『生成式有效视图』另案」 | `ADR-GOV-01` D1 |
| F-9 | `docs/adr/README.md` §6.3 已登记归档件位置与取代者；`docs-archived/adr/README.md` 载有全量归档清单 | `docs/adr/README.md:145-153` · `docs-archived/adr/README.md:19,25,27` |

### 问题

引用一个**已归档**或**从未签发**的 ADR，在本仓产生两类实质危害：

1. **可解析性**：读者按 `ADR-CEP-00A` §3.7 的映射表去查真源 ⇒ 文件不存在（伪引）；按 `ADR-DGPU-08` 去找「23 ABI 冻结」⇒ 该提案从未签发，无决策效力。
2. **效力性**：未签发提案若被现役文档当作「已实施契约」引用（`AGENTS.md` KEY INVARIANTS 曾把 `DGPU-05~09` 当承重契约），等于**追溯赋予决策效力** —— 而这 11 份从未过 oracle→critic 双审、无 Verification 判据。

⛔ 处置受两条既有纪律夹逼：`ADR-GOV-01` D1（`ADR-CEP-*` 正文不可改）与 `docs/adr/README.md:3`（ADR 不可变，只追加 SU）。

---

## Decision

采用**三态引用分类 + 载体边界处置 + 指针解析登记（SU）**三件套；**未签发提案不复活**。

- **D1 · 引用有效性三态**（按**被引 ADR 的状态**判，与引用方载体无关）

  | 态 | 判据 | 引用含义 |
  |---|---|---|
  | (a) 在役已签发 | 文件在 `docs/adr/` 且状态 ∈ 已签发/Accepted | 有效，⛔ 无需处置 |
  | (b) 已签发 + 已归档 | 文件在 `docs-archived/adr/`（如 `ADR-X.1`/`X.7`/`X.19`） | 引用**须解析**：登记归档位置 + 现行取代者；⛔ 不得「复活」 |
  | (c) 未签发提案已归档 | 文件在 `docs-archived/adr/` 且原状态为 📋 提案（如 `ADR-DGPU-01~10`/`ADR-X.12`） | **不承载决策效力**；⛔ 不得「签发复活」；引用须改指或显式标注 |

- **D2 · 载体边界（三类）** —— 判据口径：**是否被现役闸或读者当作当前真源**

  | 类 | 范围 | 处置 |
  |---|---|---|
  | **I · 现役 ADR 正文** | `docs/adr/**` | ⛔ 不改正文（`ADR-GOV-01` D1）⇒ **只追加 SU 登记解析**（D5） |
  | **II · 现役文档 / 契约 / 代码 / 治理面** | `docs/architecture/**` · `docs/designs/**` · `docs/guide/cep-usage.md` · `docs/pcie/**` · `docs/research/**`（附属调研面 · 引用为描述性）· `openspec/specs/**`（现役系统契约面）· `docs/REPO-MAP.md` · `AGENTS.md` · `include/**` · `src/**` · `cpptlm*/**` · `.rddf/roadmap/**` · `.rddf/improvement-suggestions.md` · `scripts/**` · `test/**` | **应修**：按 D3/D4 改指或标注；⚠️ **append-only 面例外**：台账 / improvement 的旧行**不改写**（只追加更正行，见 `obj-cpptlm-health-remediation` §11 规则）；`scripts/**` `test/**` 的引用须按 D4 判定（判据文本/机器消费文本 ⇒ 先过层 0） |
  | **III · 历史快照** | `docs/archive/**` · `docs-archived/**` · `docs/implementation/**`（时点快照证据 · per `arch-docs.json` `exclude_paths` 理由；⚠️ **freeze manifest 除外** —— 它按 D5 授权链 `--update`，不是历史快照）· `docs/superpowers/**` · `.rddf/reviews/**` · `.rddf/state/**` · `openspec/changes/archive/**` | ⛔ **不改写**：旧路径在快照内是**时点事实**的一部分 |

  - **D2a · 层 0：冻结/机器锚定覆盖（高于 II/III）**：若 II/III 中某文件同时命中 CEP 冻结清单（`docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json`）或被机器锚点/consumer 守卫（`VIRTUAL_PATHS`、零 diff 冻结头守卫、`docs_sync_check` 豁免语义等）⇒ **先按层 0 处理**：文档类走授权链（台账 Entry + freeze `--update`）或改为文末 SU；**代码冻结头（`.hh` 等）无 SU 形态** ⇒ 注释引用须走对应 consumer 的零 diff 守卫授权链（须先核该头是否被零 diff 守卫覆盖），登记面落台账/清单；⛔ 不得因“属于 II 类”而直接批量替换。D6 闸的扫描面亦须排除 III 类，且对层 0 文件只做“可解析性判定”，不自动生成改写动作。

- **D3 · 未签发提案不复活 ⇒ 退役后统一改引用**（裁决 backlog 的二选一）

  裁决：**退役后统一改引用**（选项 B），⛔ 不复活（选项 A）。

  理由：① **事实** —— 这 11 份是 📋 提案，从未过 oracle→critic 双审、无 Verification 判据、无签发记录；「复活」= 追溯赋予决策效力，与「未签发」这一事实冲突，且不可机判；② **上位裁决** —— 2026-12-24 用户裁决「移入归档 + 登记 backlog 后续处理」，「后续处理」= 收敛引用面，不是复活；③ **先例边界** —— `ADR-X.19` 一次性例外归档是「**已签发** ADR 可归档」，⛔ **不构成**「未签发提案可复活」的先例；④ **代价可控** —— 改引用是文本级收敛（可机判、可回归），复活是语义级赋权（不可机判）。

  ⛔ 本 ADR **不设复活通道**：将来若确需复活某份，走「新立 ADR + 取代链登记（`Superseded-By` / 取代关系）+ 用户显式裁决」（新 ADR，非对归档件的复活性改写）。

- **D4 · 退役 ≠ 弃用：约束仍有效的引用必须改指真实来源**

  被引提案若承载**仍然有效**的约束（D4 的典型：`ADR-DGPU-08` 的「23 ABI 冻结」），「不复活」**不等于**「让该约束随提案失效」。处置三分支（见下），**不得留悬空引用**，且每条改指须给 `target_source_kind`（来源可判性）：
  - **(i) `in_repo_backed`** —— 约束有**仓内**真实来源（现役 ADR / spec / 测试 / 契约闸）⇒ **改指该来源**（给 `file` 或 ADR 编号）。
  - **(ii) `remote_backed`** —— 约束的真实来源在**仓外**（典型：`23 ABI 冻结` → `ADR-088` §D5，Hub 仓 UsrLinuxEmu，本仓无正文，`docs/adr/README.md:141` 已登记）⇒ **改指该外部锚点并写明「本仓无正文，须经 Hub 仓核实」**；⛔ 未核实的细目（如「23 个具体函数」）**不得**在登记表里写成已确认事实 ⇒ 标 `needs_hub_verification`。
  - **(iii) `no_source`** —— 约束无来源且已失效 ⇒ **标注为「未签发提案（历史）」+ 明示失效或指向现役等价物**。

  ⛔ 判据：只标「未签发」而不给替代指向/失效判定，**不算完成**（读者仍无法判定该约束是否有效）。

- **D5 · 冻结面指针的解析登记（SU）** —— #1 的合规执行口径

  - 落点：**文末追加** `## Status Update <date> —— <topic>` 段（沿用 `ADR-CEP-*` 既有纪律：`AGENTS.md`「ADR 不可变 + Status Update」先例 + `ADR-CEP-00A:234-259` 的「末尾追加 + 编辑禁令」范式）；
  - 内容四要素：**旧指针原文** → **归档位置** → **现行真源/取代者** → **语义现状**（是否已被取代）；
  - ⛔ **不改正文**（含表格行、锚点行）；⛔ 不改既有 SU 原文（append-only）；
  - ⛔ **不引入「生成式有效视图」**（`ADR-GOV-01` D1 留下的另案）：理由 —— ① 对本轮 7 处是过度工程（4 条 SU 即可覆盖）；② 对 168 处**按名引用无效**（按名引用不产生断链，生成视图不解决「引用了无决策效力文档」）；③ 会引入**第二套真源视图面**，与「ADR 不可变 + SU」纪律相悖。若 D6 的闸落地后仍不足，另案再议。
  - **治理代价（必须登记）**：4 份目标 ADR 全在 **M1 冻结清单**（`docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json` 的 `globs` = `docs/adr/ADR-CEP-*.md`，逐文件 sha256）⇒ 追加 SU **必然**改变其 hash ⇒ 须走既有授权链：**①** 台账 `.rddf/roadmap/objectives/obj-cep-platform.md` §11 追加授权 Entry（entry id 即授权记录）→ **②** `bash scripts/test/cep_freeze_check.sh --update --authorized-by "Entry #N"` 重算并写回 manifest。先例：`ADR-CEP-00A` SU 2026-11-11（per 台账 Entry #338）。⛔ 未取得台账 Entry 授权前**不得**改这 4 份文件（否则冻结闸红 = 越权改冻结面）。

- **D6 · 常驻闸（建议 · 分派）** —— 「ADR 指针解析闸」

  判据（交 builder 实施）：扫描**现役载体**（D2 的 II 类 + I 类 ADR 的显式路径行）中的 `docs/adr/<file>.md` 形式反引号路径 ⇒ 该路径须满足二选一：① 文件存在；② 在 `docs-archived/adr/README.md` 的归档清单中有登记行（⇒ 已解析）。
  ⛔ 本轮**不**纳入「按名引用未签发提案」的自动判定（需语义判别，二期再议）。
  ⚠️ 闸**不得**覆盖 III 类历史快照（快照内旧路径是事实，不是漂移）⇒ 扫描面须按 D2 的载体类枚举，不做全仓无差别 grep。

- **D7 · 分派矩阵**（谁改哪一面）

  | 面 | 执行者 | 本轮动作 |
  |---|---|---|
  | `docs/adr/**` 正文 | architect | ⛔ 不改正文；只追加 SU（#1，4 份 `ADR-CEP-*`） |
  | `docs/architecture/**` `docs/designs/**` `docs/guide/cep-usage.md` `docs/research/**` | architect | 出**分类清单**；改写由实施 change 承接 |
  | `AGENTS.md` `docs/REPO-MAP.md` `docs/pcie/**` 代码注释 `openspec/specs/**` | builder | 由实施 change 承接（分类清单给出逐条处置） |
  | 历史快照（III 类） | ⛔ 无人 | 不改写 |
  | D6 闸脚本 | builder | 实施 change 承接 |

  - **D7a · OpenSpec 联动（实施 change 必带）**：凡改写涉及 `openspec/specs/**`——
    · 若动到 Requirement 标题（本轮实测有 4 处）须走 `RENAMED` delta 并 `openspec validate --strict`；
    · 若动到跨文档引用的 Scenario 或修订流程规则，须与 `docs/designs/*/architecture.md` 等引用方**同一 change 内同步**改契约，并跑对应 spec strict 闸；
    · 命中冻结 spec 者另走层 0 授权链（D2a）。
  - **D7b · 核实渠道**：`remote_backed`（D4(ii)）的细目核实须交由有 Hub 仓读权限的会话/跨仓通道；本仓规则只写已确认边界（如「0 新增原则 vs 本仓函数集/4 头集」），⛔ 不代填 Hub 正文细节。

  ⇒ **本轮 architect 只交付三件**：本 ADR（规则）· #1 的 4 条 SU（止血）· 分类清单（`.rddf/reviews/adr-reference-registry-2026-12-27.tsv`，供实施 change 逐条执行）。
  ⇒ **引用面批量改写不在本轮** —— 台账已判定其为「独立工程量 + 需逐条分类」，且误改真源文档的代价高于本轮收益。

---

## 选项对比表

| 方案 | 结论 | 理由 |
|---|---|---|
| A · 签发复活 11 份未签发提案 | **否决** | 与「未签发」事实冲突；从未过双审、无 Verification 判据；追溯赋权不可机判；上位裁决（2026-12-24）已定「归档 + 后续处理引用面」 |
| **B · 退役后统一改引用（本 ADR）** | **采纳** | 与归档裁决一致；文本级收敛可机判可回归；⛔ 不改变任何既有决策的效力与历史 |
| C · 生成式有效视图（脚本 + 生成文档，ADR 正文零改） | **部分采纳（转 D6 闸）** | 对 7 处冻结面指针是过度工程、对 168 处按名引用无效、会引入第二套真源视图面 ⇒ 不作主处置；其「机器化解析」诉求由 D6 闸承接 |
| D · 冻结面 ADR 就地改正文路径 | **否决** | `ADR-CEP-*` 属 CEP 冻结面 + `(file,line,symbol)` 机器锚定 + `ADR-GOV-01` D1 明文不适用 ⇒ 改正文会破坏 hash 与锚点 |
| E · 维持现状，只在台账记 deferral | **否决** | 指针漂移持续扩大（现役载体 **379 处**：按名 355 + 显式路径 24，另 445 处历史快照）；`AGENTS.md` 把未签发提案当承重契约的误导面继续存在 |

---

## 后果 / 代价

- **正面**：读者在 `ADR-CEP-*` 原处即知「该指针指向哪里、现在归谁管」；未签发提案不再被当作决策依据；引用面收敛有了可机判的分类清单与统一口径；D6 闸可防复发。
- **负面**：4 份 `ADR-CEP-*` 各增一段 SU（CEP ADR 的 SU 段已占正文约 44%，本轮再增 4 段）；实施 change 需逐条处理 **379 处**活载体引用（按名 355 + 显式路径 24；另 445 处历史快照按 D2 不改写）⇒ 独立工程量。
- **风险**：① SU 登记被写成「新生效约束」⇒ 越权改变 CEP 语义 ⇒ 靠「只登记解析、不新增 SHALL」+ 审查配对兜底；② 批量改引用时把**历史引文**（`commit SHA + 旧路径:行号`，`ADR-GOV-01` D2 禁区）误改 ⇒ 靠分类清单的 `historical_citation` 类别与「保留旧路径 + 标历史引文」口径兜底；③ D4 漏判 ⇒ 有效约束随提案失效 ⇒ 靠「只标未签发不算完成」的完成判据兜底；④ D6 闸误报（`docs-archived/` 有登记但读者仍需跳转）⇒ 闸只判「可解析」，⛔ 不判「语义等价」。
- **回滚**：revert 本 ADR 与相关 SU commit；历史仍可经 git 恢复（SU append-only ⇒ revert 后无残留语义）。

---

## Verification（前瞻可勾选判据）

- [ ] **V-GOV2-1（#1 止血）**：4 份 `ADR-CEP-*`（`ADR-CEP-00` / `ADR-CEP-00A` / `ADR-CEP-02` / `ADR-CEP-05`）各文末追加 1 段 SU，四要素齐（旧指针原文 / 归档位置 / 现行真源 / 语义现状）；⛔ 既有正文与既有 SU 段逐字未变。**取数**：逐文件 `grep -c '## Status Update'` 增量 = 1；`git diff` 的改动行全部位于各文件文末新增段内。
- [ ] **V-GOV2-2（分类清单）**：`.rddf/reviews/adr-reference-registry-2026-12-27.tsv` 为**初筛草稿（v1）**，覆盖 11 份归档提案在全仓的引用面（824 行：活载体 379 + 历史快照 445），逐行给 `carrier_kind` / `ref_form` / `disposition` / `needs_human` / `procedure`。**本轮状态**：v1 已落盘供人工审阅；**实施 change 开工前**须按修订后 D2（含 D2a 层 0）+ `git ls-files` 重生成 v2 并复核“已跟踪/未跟踪”口径。⛔ v1 不得作为批量改写的直接执行输入。
- [ ] **V-GOV2-3（不复活 · 终态判据，随收敛 change 验收；本轮只验登记表覆盖）**：仓内**无**任何文档把 11 份未签发提案表述为「已签发 / 已实施 / 现行契约」。**取数**：`grep -rn "ADR-DGPU-0[1-9]\|ADR-DGPU-10\|ADR-X\.12" --include=*.md docs/ AGENTS.md` 命中行中，无「已签发/已实施/现行契约/唯一真源」定性表述（描述历史归档事实的表述除外，且须带 `docs-archived/adr/` 路径限定）。
- [ ] **V-GOV2-4（约束不悬空 · 终态判据，随收敛 change 验收；本轮只验登记表覆盖）**：F-7 的「23 ABI 冻结」类引用全部改指真实来源（`ADR-088` §D5）或显式标注来源不可得；⛔ 不存在「per 未签发提案」且不给替代指向的引用。**取数**：`grep -rn "per ADR-DGPU-08\|ADR-DGPU-08" --include=*.cc --include=*.hh --include=*.md .` 命中行逐条有处置记录。
- [ ] **V-GOV2-5（闸落地，后续实施 change）**：D6 的「ADR 指针解析闸」落地并注册 ctest。**前置**：不得在存量 379 处未收敛时直接全量红灯；须采用“grandfather 基线只减不增 → 终态清零”或“随收敛 change 同批上线”。闸须排除 III 类快照与 D2a 层 0 冻结文件的自动改写；对 F-2/F-5 类失效路径必红。**取数**：闸脚本 rc=0 + 反向 fixture 必红。
- [ ] **V-GOV2-6（审查闭环）**：本 ADR 经 oracle → critic 双审，BLOCKER 全闭（≤1 次复审）；审稿报告落 `.rddf/reviews/ADR-GOV-02.md`；Status 由 Proposed 转 Accepted 须用户显式裁决。

---

## 关联

- `ADR-GOV-01`（分层修订策略；D1 为本 ADR 的直接前置）
- `docs/adr/README.md` §6.3（归档件登记）+ §7（抽取契约）
- `ADR-X.20`（事务身份现行真源：`ADR-X.1` 的取代者）
- backlog `cpptlm-arch-doc-proposal-adr-convergence`（引用面收敛的实施 change 待立项）
- 台账 `.rddf/roadmap/objectives/obj-cpptlm-health-remediation.md` §11（deferral-rationale 第 1 条失真表述，随本 ADR 落地修订）
