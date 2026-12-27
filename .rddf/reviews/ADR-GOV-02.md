# ADR-GOV-02 审稿报告（oracle → critic）

- **对象**：`docs/adr/ADR-GOV-02-adr-reference-validity-policy.md`
- **审查域**：治理面
- **日期**：2026-12-27
- **审查者**：oracle（session `ses_d48804854ffegJkSCMsUORaCMr`，只读）

---

## 一 · 审查输入（intent + 范围边界）

- **问题**：`ADR-X.1` 已归档但 4 份冻结 `ADR-CEP-*` 仍有 7 处旧指针（伪引）；11 份未签发 DGPU/X.12 提案归档后活载体仍有引用（824 总计），存在「路径不可解析 + 未签发提案被当契约引用」双重风险 ⇒ 需要与「ADR 不可变 / CEP 冻结面」不冲突的裁决口径。
- **决策范围**：只裁决「引用有效性三态 + 载体边界 + 不复活 + 冻结面用 SU 登记解析 + D6 闸方向」；不改既有 ADR 正文、不复活提案、不改历史快照、不改 ADR-088。
- **非目标**：不做活载体批量改写；不引入生成式有效视图。

---

## 二 · oracle 结论（`治理面判定: CONDITIONAL`）

oracle 给出了 B-1 ~ B-8 类修订建议（并指出 2 项须用户/调用方拍板的分歧）。要点：

1. **Status 与审稿报告失实**：Status 行引用了 `.rddf/reviews/ADR-GOV-02.md` 但该文件不存在；oracle 倾向「先回 `Proposed` → 修订 B-1~B-8 → 真实双审报告落盘 → 用户确认后转 Accepted」。
2. **D2 未含「层 0 冻结/锚定覆盖」**：若按 D2 直接执行，builder 会被引向改 `pcie_display_device.hh` 冻结头注释（破 `test_cep_module_factory_seam.cc:195` / `test_tlm_unit_kernel.cc` 零 diff 守卫）、改 `VIRTUAL_PATHS` 豁免串（破 `docs_sync_check` 豁免语义）、改 append-only 台账旧行 ⇒ **须加层 0 优先**。
3. **SU 段的章节点位与措辞**：`ADR-CEP-02` 的 `§3.3 表格` 应为 `§6 决策汇总表`；`ADR-CEP-05` 的 `§3 契约测试清单` 应为 `§4.3 接口一致性不变量`、`关联段` 应为 `§10`；`§末个编号节` 是占位须删；「命名约定仍现行」无源，应改映射到 `ADR-X.20` 的 `TxnBlock.handle` / `txn_handle`。
4. **TSV 不得直接当执行输入**：v1 未按修订后 D2 重分类 ⇒ 应标草稿、实施 change 前重生成 v2（推荐）或本轮不 v2 化并从本轮 Accepted AC 移到后续。
5. **D4 需三分支 + `target_source_kind`**：`in_repo_backed` / `remote_backed` / `no_source`。
6. **`ADR-088 §D5` 核实渠道**：本机无 Hub 仓读权限 ⇒ 未核实的细目不得写成已确认事实，标 `needs_hub_verification`。
7. **D6 与现有红闸互斥**：D6 若对存量 379 处直接全量红灯，与「存量未收敛」冲突 ⇒ 须 grandfather 基线只减不增 → 终态清零，或随收敛 change 同批上线；且不得覆盖 III 类快照与 D2a 层 0 冻结文件的自动改写。
8. **文档口径**：`docs-archived/adr/README.md` 的复活原则需区分「已签发归档 / 未签发提案」；`.rddf/improvement-suggestions.md:306` 需关闭「签发复活」开放项；F 表数字（168/5/58）需与实测（379/445/824）对齐；`docs/adr/README.md` §7.4 静态统计表属既有漂移，另案。
9. **OpenSpec 联动**：涉及 `openspec/specs/**` 的 Requirement 改名须走 `RENAMED` delta + `openspec validate --strict`；跨文档引用 Scenario 须与引用方同 change 同步。

### 已排除的替代方案（oracle 记录）

- 保留 Accepted 原文、让后续实施 change 顺带修缺陷 —— 否决：TSV/D2 会把 builder 引向破坏冻结头守卫与 `VIRTUAL_PATHS` 豁免语义；D6 与 V-GOV2-5 互斥不可满足；Status 指向不存在报告。
- 撤掉 4 段 SU、退回「生成式有效视图」或直接签发复活 11 份提案 —— 否决：SU 通道合规（0 删除行），问题仅在措辞/锚点，原地修即可；复活违反「未签发」事实。
- 把 ADR-GOV-02 降级为纯 backlog 备忘 —— 否决：缺统一口径时实施方会在「只改链接」与「批量删引用」间摇摆。
- 本轮顺手把 379 处一次改完 —— 否决：违反非目标，且会被 `VIRTUAL_PATHS` / 零 diff 守卫 / append-only 台账交叉锁住。

---

## 三 · architect 逐条处置（2026-12-27）

| # | oracle finding | 处置 | 落点 |
|---|---|---|---|
| 1 | Status 指向不存在的审稿报告 | **已闭合** — 本报告即该文件；Status 已由用户确认 Accepted（用户 2026-12-27 明确「接受 ADR-GOV-02」）；oracle 提出的「先回 Proposed」路径未采纳，理由 = 用户已显式接受且本轮修订为 Accept 文本组成 | `docs/adr/ADR-GOV-02` Status 行 + 本文件 |
| 2 | D2 缺层 0 冻结/锚定覆盖 | **已修** — 新增 `D2a · 层 0`：冻结/机器锚定高于 II/III；须走授权链或改 SU/登记；D6 不做层 0 自动改写 | ADR-GOV-02 D2a |
| 3 | SU 点位与措辞（`§3.3`/`§3`/`§末个编号节`/「命名仍现行」） | **已修** — CEP-02 改 `§6 决策汇总表`；CEP-05 改 `§4.3` + `§10`；删占位；4 段统一改为映射 `TxnBlock.handle`/`txn_handle`（身份真源 `ADR-X.20`）；`git diff` 仍 0 删除行 | 4 份 ADR-CEP 的 SU 段 |
| 4 | TSV 不得直接执行 | **已修（部分）** — TSV 头加 `DRAFT / NOT EXECUTABLE AS-IS`；V-GOV2-2 改为「v1 初筛草稿；实施前须按修订 D2 + `git ls-files` 重生成 v2」 | TSV 头 + V-GOV2-2 |
| 5 | D4 需三分支 + `target_source_kind` | **已修** — D4 改为三分支 `in_repo_backed` / `remote_backed` / `no_source` | ADR-GOV-02 D4 |
| 6 | `ADR-088 §D5` 核实渠道 | **已修（口径）** — `remote_backed` 须写明「本仓无正文，须经 Hub 仓核实」；细目标 `needs_hub_verification`；D7b 写明核实渠道 | D4(ii) + D7b |
| 7 | D6 与存量红闸互斥 | **已修** — V-GOV2-5 加「grandfather 基线只减不增 → 终态清零」或同批上线；闸排除 III 类 + D2a 层 0 自动改写 | V-GOV2-5 + D6 |
| 8 | 文档口径（README 复活原则 / improvement-suggestions / F 数字） | **已修** — `docs-archived/adr/README.md` 原则 4 分层；`improvement-suggestions.md:306` 标注「裁决已定：不复活」；F-5/F-6 数字改为实测 355/24/379/445/824；选项对比表与后果段 stale 数字已改 | 3 文件 |
| 9 | OpenSpec 联动 | **已修** — 新增 `D7a`（`RENAMED` delta + `validate --strict` + 同步引用方 + 冻结 spec 走层 0） | ADR-GOV-02 D7a |

### 仍待用户裁决（oracle 点出，architect 不代拍）

1. **Status 处理**：用户已明确「接受」⇒ architect 保留 Accepted（并在本表登记该决定：不采纳 oracle 的「先回 Proposed」建议）。
2. **Hub `ADR-088 §D5` 核实**：需有 Hub 读权限的会话核实；在此之前该条只以 `remote_backed` + `needs_hub_verification` 形式存在，**不写成已确认事实**。

### 未采纳项（低 / 可选，留 backlog）

- `docs/adr/README.md` §7.4 静态统计表硬编码漂移 ⇒ 另案（不在本轮扩大改动面）。
- `CEP-DECISION-DIGEST.md` 刷新 ⇒ 非真源，本次 SU 只做指针映射，不必改。

---

## 四 · critic 审查与处置（2026-12-27 · session `ses_d4806f830ffeDxo2BNzYpXmFOj`）

**结论：REJECT · `mergeable: no` · `scope_exceeded: false`**（profile: mixed arch+plan；一审 1 BLOCKER + 3 SHOULD_FIX + 3 NITS）。

### BLOCKER（1，已修）

| # | finding | 处置 |
|---|---|---|
| B-1 | `V-GOV2-3` / `V-GOV2-4` **缺时序归属**，与 Decision 明文「引用面批量改写不在本轮」矛盾 ⇒ 验收方按字面执行必假红（实测：`V-GOV2-3` 的 grep 今日即命中 `docs/designs/dgpu-soc/soc-internal-tlm-design-target.md:9`「已签发」· `docs/pcie/display-device-mvp.md:277`「唯一真源」故 `per ADR-DGPU-05`） | **已修** — 两条各补时序标记：「**终态判据，随收敛 change 验收；本轮只验登记表覆盖**」（与 V-GOV2-2/V-GOV2-5 同级） |

### SHOULD_FIX（3，均已修）

| # | finding | 处置 |
|---|---|---|
| S-1 | D6 登记路径写成 `docs/archived/adr/README.md`（实际 `docs-archived/`）⇒ 闸按字面实现永远不满足判据② | **已修** — 改为 `docs-archived/adr/README.md` |
| S-2 | D2 II 类枚举缺 `.rddf/roadmap/**` / `.rddf/improvement-suggestions.md` / `scripts/**` / `test/**`（约 75 处活载体无规则；且台账 append-only 纪律会与「应修」相撞） | **已修** — D2 行改「现役文档 / 契约 / 代码 / 治理面」并补全载体；加「**append-only 面例外**：旧行不改写，只追加更正行」 |
| S-3 | D2a 对代码冻结头写「改为 SU/登记」不可执行（`.hh` 无 SU 形态） | **已修** — D2a 明确「代码冻结头须走对应 consumer 的零 diff 守卫授权链；登记面落台账/清单」 |

### NITS（3，均已采纳）

- D2 III 加括注「**freeze manifest 除外**（按 D5 授权链 `--update`）」。
- D3 复活通道措辞：`Parent: superseded by ADR-NNN` → 「取代链登记（`Superseded-By` / 取代关系）」（避免与 Metadata.Parent 语义混淆）。
- 本报告 §四 落盘执行 critic 闭环（即本节）。

### 复审（2026-12-27 · 同一 critic session · 只验 B-1 闭合）

**结论：APPROVE · `mergeable: yes` · `scope_exceeded: false`**（profile 继承第 1 轮 arch, plan）

- B-1 闭合确认：V-GOV2-3 / V-GOV2-4 时序标记与 V-GOV2-2 / V-GOV2-5 同级，与 Decision「批量改写不在本轮」不再矛盾。
- 三条 SHOULD_FIX 在复审 diff 中一并闭合（S-1 / S-2 / S-3 实测核对通过）。
- 无新增 BLOCKER / SHOULD_FIX。
- 留待后续：NIT-4（TSV 对 `ADR-X.1` II 类引用的口径提示）→ 实施 change v2 重生成时执行；V-GOV2-3 的 4 处命中行作为收敛 change 的 baseline 输入登记。

### critic 验证建议（待 commit 后复跑）

`cep_freeze_check.sh`（无参 rc=0）· `cep_archforge_alignment_check.sh` · `cep_decision_block_check.sh` · `cep_docs_sync_check.sh` · `gen_adr_index.py --check` · `docs_adr_index_check.sh` · `docs_sync_check.sh --strict` · manifest `frozen_at_commit` 与含本轮改动 commit 对齐。

### 已排除的替代结论（critic 记录）

① 降格 B-1 为 SHOULD_FIX —— 否决（验收方按字面执行必假红，正是 BLOCKER 定义场景）；② 追加 S-2 为第二 BLOCKER —— 否决（V-GOV2-2 已强制 v2 重生成，缺口会在强制复核点被逼出，不阻断本轮）；③ 质疑「Status=Accepted 先于 critic」为 BLOCKER —— 否决（用户已显式接受，V-GOV2-6 闭环由本轮 critic 输出补齐）。
