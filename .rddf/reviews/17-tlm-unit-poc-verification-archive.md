# 归档决策记录 — `docs/architecture/17-tlm-unit-poc-verification.md` 移出真源面

> **决策日期**: 2026-12-24 · **角色**: architect（决策与内容）· builder（移动与索引同步）· **用户裁决**: 归档（⛔ 非物理删除）
> **关联**: 退役 change `cpptlm-tlm-unit-retire-poc`（`openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/`）· 载体 ADR `ADR-X.18`（Accepted）· 审查见 §八

---

## 一、决策

将 `docs/architecture/17-tlm-unit-poc-verification.md` 移出**真源 1**（`docs/architecture/`），归档至
`docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md`（`git mv`）。

**⛔ 不做物理删除** —— 见 §二 约束 C-1。

---

## 二、依据（可判）

### 允许移出的依据

| # | 事实 | 证据 |
|---|---|---|
| E-1 | PoC 代码面已物理删除 | commit `69ac52f1`：删 `include/poc/` + `src/poc/` + `test/test_tlm_unit_poc_*.cc` + `cpptlm_poc` target（⛔ 不固化文件数） |
| E-2 | spec 已退役 | `openspec/specs/tlm-unit-poc-verification/spec.md` 已删 |
| E-3 | §6 判据**非全部迁移**，而是四类分别处置 | 退役 `openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/design.md` §3 的映射表 = `migrated` / `covered` / `drop` / `superseded`（`drop` = fixture 私有或已被标准测试覆盖；`superseded` = 被 `ADR-X.25` D25-3「允许任意多入向」取代）⇒ **⛔ 不得概括为「45 条已迁」** |
| E-3b | §6 判据条数口径 | **47** 条（2026-12-09 收录 `P-6.2a`/`P-6.2b` 后；此前 45）—— 审计口径 `.rddf/reviews/tlm-unit-decision-alignment-audit.md`「判据集（doc17 §6，名抽取）= 47」 |
| E-4 | 决策已升格 | `ADR-X.18` Accepted（Verification 20/20 已勾，2026-12-18）；本文 §5 裁决 3/4 已升格该 ADR |
| E-5 | 延期判据的**义务仍延续**（⛔ 非终止） | 仅剩 V17-17 / V17-21 两条未勾；其 `deferral-rationale`（D4）**仅关闭本轮审计 objective**，**复核义务延续至 2027-03-22** —— `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` 的 D4 行「到期复核 2027-03-22」+ `.rddf/improvement-suggestions.md`「D4 … **未到期**（复核点 2027-03-22）」⇒ **归档不代勾、不勾销** |
| E-6 | 历史不丢 | 退役全过程有 openspec change 完整记录（`2026-12-24-cpptlm-tlm-unit-retire-poc/{proposal,design,tasks,specs}`） |

### 约束（决定「归档」而非「删除」）

**C-1** —— `docs/adr/ADR-X.18:211` 的「关联」段明写：

> **载体文档**：`docs/architecture/17-tlm-unit-poc-verification.md` v0.2 —— §6 P0 节是本文的实施判据；⚠️ 本文的 D4 措辞**收紧于** doc17 裁决 4

已签发（Accepted）ADR 把本文声明为**载体文档** ⇒ 物理删除会断掉决策链；ADR 正文不可变（只能追加 `## Status Update`）⇒ **归档可维持该链，删除不可**。

**C-2（版本承接）** —— `ADR-X.18:211` 原指 **v0.2**；本次归档快照为 **v0.3**（含 v0.2→v0.3 的 critic 轮 0 BLOCKER + 1 SHOULD_FIX + 3 NIT 修订）⇒ 归档件即 v0.3 全文，版本承接须显式登记（见 `ADR-X.18` SU「版本承接」条）。

---

## 三、归档判据对照（`docs/archive/README.md`）

| 判据 | 对照 |
|---|---|
| 归档判据① 时点快照，结论已固化到别处 | ✅ §6 判据按退役 `design.md` §3 四类处置（其中 `migrated`/`covered` 已落标准 TlmUnit 测试）；§5 裁决 3/4 已升格 `ADR-X.18` |
| 归档判据② 已闭环 | ✅ PoC change `cpptlm-tlm-unit-poc` 已归档（2026-12-05）；退役 change 已归档（2026-12-24） |
| 归档判据③ 被取代的设计稿 | ✅ 被标准 TlmUnit 测试 + `ADR-X.18`（Accepted）取代 |
| ⛔ 不归档：真源文档 / 活跃契约载体 / 仍在飞行的规范 | ⚠️ **移出真源面是本次动作的前提**（归档动作本身即解除「真源文档」身份）；**「活跃契约载体」已解除** —— 原引用 doc17 §7.3 的**现行规则所有权**已迁至 `test/LEGACY-PATH-MIGRATION.md` + 对账闸 `scripts/test/tlm_unit_migration_ledger_check.sh`（§四 同步清单 #10），doc17 仅作**历史出处** |

**归档件格式**（按 `docs/archive/README.md` + `docs/archive/architecture/01-hybrid-architecture-v2-archived-2026-10.md` 先例）：
**归档件只读、不重写；仅在文件顶部追加 `## 归档说明`**（何时 / 为何 / 从哪来 + 判据去向 + 义务结算）。

---

## 四、同步清单（13 处 · 角色归属）

| # | 位置 | 动作 | 角色 | 状态 |
|---|---|---|---|---|
| 1 | `docs/architecture/17-…md` → `docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md` | `git mv` + 顶部追加 `## 归档说明`（含原路径→新路径） | builder | ✅ |
| 2 | `docs/architecture/README.md` | 列表行删除 + 「已归档文档」区新增登记行（真链接 → 归档件） | builder | ✅ |
| 3 | `docs/archive/README.md` 分类索引 | `architecture/` 5 → 6；**既存漂移** `designs/` 1 → 2、`process/` 1 → 2 | builder | ✅ |
| 4 | `docs/ONBOARDING.md:103` | 「架构真源」清单删本文 | builder | ✅ |
| 5 | `docs/README.md` §3.1 | 份数 36 → 39 并补口径（顶层 23 含 README + `cep/` 9 + `examples/` 7）—— 顺带修正既存漂移（实测 40 ≠ 原写 36） | builder | ✅ |
| 6 | `docs/README.md` §3.2 | 份数 42 → 43 并补口径（归档件，不含各目录 `README.md`） | builder | ✅ |
| 7 | `scripts/test/docs_sync_check.sh` `VIRTUAL_PATHS` | 加旧路径（AGENTS.md 明文：提及已删除/归档文件须**加条目**而非删段落） | builder | ✅ |
| 8 | `docs/adr/ADR-X-SUMMARY.md:510` | 「验证方案」行路径改指归档件（**索引同步**，非过程日志） | builder | ✅ |
| 9 | `docs/adr/ADR-X-SUMMARY.md:496` | 段标题「真源 15/16/**17**/19/20」→「真源 15/16/19/20」（层级矛盾） | builder | ✅ |
| 10 | `test/LEGACY-PATH-MIGRATION.md:7` | **活跃规则所有权迁移**：现行规则真源 = 本清单 + 对账闸；doc17 §7.3 降为**历史出处** + 归档全路径 | builder | ✅ |
| 11 | `docs/architecture/15-tlm-unit-architecture.md:385` | 关联表指针 → 归档件 + 标注「2026-12-24 已归档」 | builder | ✅ |
| 12 | `docs/adr/ADR-X.18` `## Status Update` | 追加「载体文档归档」条目（append-only；含义务语义 / 判据口径 / 版本承接 / 残余限制现行状态） | architect | ✅ |
| 13 | `docs/adr/ADR-X.22` `## Status Update` | 追加「载体文档路径迁移登记」—— 本文 `:249` 的旧路径 = **允许保留的历史引用**，解析入口 = 归档全路径（⛔ ADR 正文不可改） | architect | ✅ |

> **归属依据**：`docs/adr/README.md` 末尾「**维护**: architect（决策内容）· builder（索引同步）」；`ADR-X-SUMMARY.md` 末尾「过程日志、审稿轮次、finding 编号一律落各 ADR 的 `## Status Update` 段或 `.rddf/reviews/`，⛔ 不进本文件」⇒ **不给 `ADR-X-SUMMARY.md` 新增 Status Update 段**，只做索引同步。
>
> **⛔ 不改 ADR 正文**：`ADR-X.22:249` 的 doc17 路径**保留原文**，改用 SU 登记解析入口（§四 #13）。

---

## 五、明确不做（范围边界）

| 项 | 理由 |
|---|---|
| `docs/architecture/15-` / `16-` / `19-` / `20-` | **在役真源文档**（引用 31 / 38 / 20 / 39 处）⇒ 不移除；仅同步 15- 的关联表指针（#11） |
| `examples/cep_poc_spike_s{1,2,3}.cc` · `test/test_cep_poc_spike_verification.cc` | **CEP PoC spike**，与 TlmUnit PoC 无关 ⇒ ⛔ 勿误删 |
| `.rddf/` 台账引用（improvements / reviews / roadmap / handoffs） | 历史档案，append-only ⇒ 不改（含 E-5 所引 D4 行与 backlog 行 —— **它们正是义务延续的登记面**） |
| `docs/architecture/examples/**` | 在 `arch-docs.json` 的 `exclude_paths` 内 ⇒ 不动 |
| `.rddf/config/arch-docs.json` 的 `arch_paths` | 归档区本就不属架构文档面 ⇒ 不扩写集 |
| V17-17 / V17-21 的**实施承接载体** | ⛔ 需用户裁决（取消 / 重挂）—— 见 §九 |

---

## 六、验证计划（收口前必跑，全绿方可提交）

```
bash scripts/test/docs_index_consistency_check.sh            # 判据② 链接可达（登记行去链接化 ⇒ 不死链）
bash scripts/test/docs_index_consistency_check.sh --selftest # 5 变异仍全红
bash scripts/test/docs_sync_check.sh --strict                # VIRTUAL_PATHS 生效 ⇒ 0 缺失
bash scripts/test/markdown_link_check.sh --strict            # ⛔ 必须 --strict：默认模式发现死链仍 rc=0
bash scripts/test/docs_adr_index_check.sh                   # ADR 索引 74 份三合一不漂移
bash scripts/test/cep_doc_ref_check.sh                      # CEP 对外引用
bash scripts/test/cep_docs_sync_check.sh                    # CEP 契约同步

# ⛔ 份数须显式核对 —— docs_index_consistency_check.sh 不核对 docs/README.md 的份数列
find docs/architecture -name '*.md' | wc -l        # = 39（§3.1 写 39，含各 README.md）
find docs/archive -name '*.md' | wc -l             # = 44（= 43 归档件 + 根级 README.md）
find docs/archive/architecture -name '*.md' | wc -l # = 6（§四 #3 写 6）
```

---

## 七、附带发现（记录，**不在本次修**）

**F-A · `exclude_paths` 在机制实现中未生效** —— `~/.config/opencode/lib/role-policy.ts::resolveArchPaths()`（`:262`）**只读 `arch_paths`**，完全忽略 `exclude_paths`。
⇒ 配置 `arch-docs.json` 的 `note` 声称「`exclude_paths` 用于排除 arch_paths 命中但不应由 architect 改写的子路径」，但实际 `docs/architecture/examples/**`（被 exclude）仍落在 `docs/architecture` 前缀内 ⇒ **architect 可写**。
⇒ 影响本次归档？**无** —— `docs/archive` 本就不在 `arch_paths` 内（`exclude_paths` 只排除 arch_paths 已命中的子路径）。
⇒ 机制面归 builder（`lib/**`）⇒ 若要修，需另案立项。

**F-B · `docs/README.md` §3.1 `adr/` 行计数漂移** —— 写「CEP 24 · DGPU 15 · X 18 · 其他 6」= 64，`docs/adr/README.md` §1 实测为「CEP 27 · DGPU 15 · X 26 · 其他 6」= 74 ⇒ 漂移 **10 份**。
⇒ 本次**未改**（用户仅授权 architecture 行 + archive 行）⇒ 待裁决。

---

## 八、oracle 审查与处置（轮次 1）

**审查对象**: 本记录 + `ADR-X.18` 的 2026-12-24 SU 条目（`审查域: 其他审查`）
**判定**: **REJECT**（oracle 轮次 1；BLOCKER 4 类）

| # | finding（oracle 原文要点） | 核实 | 处置 |
|---|---|---|---|
| B1 | 把 `deferral-rationale` 错写成「义务终止」，与既有裁决矛盾（复核延续至 2027-03-22、backlog 登记未到期） | ✅ 成立（`obj-tlm-unit-audit-closeout.md` D4 行 + `improvement-suggestions.md:288`） | ✅ 已修：E-5 / §三 / `ADR-X.18` SU / 归档说明四处统一改为「deferral 仅关闭本轮审计、复核义务延续至 2027-03-22、归档**不代勾不勾销**」 |
| B2 | 「不再是活跃契约载体」的对照证据不完整 —— `test/LEGACY-PATH-MIGRATION.md` 仍以 doc17 §7.3 为现行规则出处 | ✅ 成立 | ✅ 已修：§四 #10 迁移规则所有权（现行真源 = 清单 + 对账闸；doc17 降为历史出处 + 归档全路径） |
| B3 | 判据迁移与计数陈述过宽（「45 条已迁」）；「本文 §5」指代不清；ADR 关联段指 v0.2 而归档的是 v0.3；SU 只引 2026-12-18 的 5 条残余限制、遗漏 2026-12-20 SU 的扩展 | ✅ 全部成立（退役 `design.md` §3 四类映射；审计口径 47；`ADR-X.18:211` v0.2 vs 归档件 v0.3；`:262` 2026-12-20 SU） | ✅ 已修：E-3/E-3b + C-2（版本承接）+ `ADR-X.18` SU 的「判据去向（⛔ 非全部迁移）」「版本承接」「残余限制的现行状态不变」三条；`docs/architecture/README.md` 登记行同步 |
| B4 | 同步清单与验证计划漏项：标题 7 vs 8；漏 `docs/README.md:79` archive 份数；漏 `ADR-X-SUMMARY.md:496` 标题；漏 `test/LEGACY-PATH-MIGRATION.md:8`；漏 15-/ADR-X.22 旧路径；`docs_index_consistency_check.sh` 不核对份数；`markdown_link_check.sh` 默认模式 rc=0 | ✅ 全部成立 | ✅ 已修：清单扩为 **13 处**（§四）；验证计划改 `find … \| wc -l` 显式核对份数 + `markdown_link_check.sh --strict` |
| N1 | E-1 的「6 头」与退役设计所列 7 文件不一致 ⇒ 取消固化数量 | ✅ 成立（实测 `include/poc/` = 7） | ✅ 已修：E-1 取消文件数固化 |
| N2 | 归档说明顶部补「原路径 → 新路径」（`docs/archive/README.md:38` 的「从哪来」） | ✅ 成立 | ✅ 已修：归档说明首块补「原路径 → 新路径」 |
| N3 | 角色分工 / 验证命令 / F-A 留在 `.rddf/reviews/` 合适；路径映射 / 版本承接 / 判据去向 / 延期事实留在 ADR SU 即可，**无需新立 ADR** | ✅ 采纳 | ✅ 已按此分布（本记录留过程与分工；ADR SU 留事实登记） |

**未采纳 / 待裁决**: 见 §九。

### 轮次 2（闭合复审 · 预算内唯一复审）

**审查对象**: 同轮次 1（本记录 + `ADR-X.18` 2026-12-24 SU 条目）+ 本轮新增 diff `5c51fab3`
**判定**: **REJECT**（残余 1 项 · B3 子项未闭合；其余 B1/B2/B4 及 B3 其余子项判闭合）

| # | 轮次 2 finding | 核实 | 处置 |
|---|---|---|---|
| B3 残余 | `docs/adr/ADR-X-SUMMARY.md:510` 已改指归档件，但仍写「判据集 P-0~P-6（**45 条**）」；现行 v0.3 审计口径为 **47 条**（2026-12-09 收录 `P-6.2a`/`P-6.2b` 后），本轮记录与 ADR SU 均已用 47 ⇒ 现行索引仍与口径冲突 | ✅ 成立（`tlm-unit-decision-alignment-audit.md:222`） | ✅ 已修：`:510` 改为「（**47 条**；2026-12-09 收录 `P-6.2a`/`P-6.2b` 后，此前 45）」 |
| B1 / B2 / B4 | 判闭合（复核义务延续至 2027-03-22 不代勾不勾销；规则所有权迁至 `test/LEGACY-PATH-MIGRATION.md` + 对账闸；13 处清单与 strict 验证/计数 39-44-6 一致） | ✅ | — |
| B3 其余子项 | 判闭合（四类处置 / v0.2→v0.3 版本承接 / 2026-12-20 残余限制扩展） | ✅ | — |

> ⚠️ oracle 权限说明：轮次 2 调用方（oracle）尝试 `git show --find-renames 5c51fab3` 取完整 unified diff 被权限拒绝，未重试/绕过；判定基于 commit stat + 当前工件 + 真源逐行证据。
> **复审预算**：本 change oracle 1 轮 + 本次 1 次闭合复审 = 预算用尽；B3 残余为单行计数修正（grep 可自证 47），不再追加第 3 轮。

---

## 九、待用户裁决（不阻塞归档，但须留痕）—— 已裁决（2026-12-24）

**V17-17 / V17-21 的实施承接载体** —— 两条判据的闭环条件涉及「修正载体文档 §6」，而归档件只读 ⇒ 需指定可写承接载体，或明确裁决「取消」。
oracle 明确要求此项须由用户裁决（「取消」或「重挂」），⛔ 不得借归档悄然终止。

**✅ 用户裁决（2026-12-24 · 选 D）**: V17-17 / V17-21 **判为仅适用历史 PoC 形态 ⇒ 随 PoC 退役作废**（deferral 取消）。
- **本记录 §九** = 裁决留痕（已录）。
- **待同步（角色归属）**：`docs/adr/ADR-X.18` 2026-12-24 SU 追加句 = architect（决策内容）；`.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §11 追加行 + `.rddf/improvement-suggestions.md:288` 注明 = planner（§12 明定本文件唯一写入方 = rdd-planner，builder ⛔ 不手改）。
- doc17 §10 两条 `[ ]` 复选框保持原样（归档件只读 + 历史不改写），其效力由本条裁决覆盖。
- ⇒ 本裁决使 2026-12-23 的「deferral-rationale（复核点 2027-03-22）」被取代：到期复核不再触发（V17-17/V17-21 已随 PoC 退役作废）。

| 候选 | 载体 | 评估 |
|---|---|---|
| A | `test/LEGACY-PATH-MIGRATION.md` | 可写、活跃，但语义不合（该文件是 legacy 路径清单，非判据载体） |
| B | `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` | 台账 append-only，**已登记**到期复核 2027-03-22 ⇒ 义务在案；但台账不承载「实施」义务 |
| C | 新建可写承接载体（如 `.rddf/roadmap/` 下的复核计划文件） | 职责清晰，但需新文件 + 台账登记 |
| D | 判为「仅适用历史 PoC 形态 ⇒ 随 PoC 退役作废」 | 等于**取消** deferral，需用户明示；与原裁决（保持未勾 + 到期复核）冲突 |

**当前状态**: 义务已在台账在案（E-5）、归档不代勾不勾销（§二 E-5 / `ADR-X.18` SU）⇒ **归档资格成立**；上表裁决**另案**执行。

---

**维护**: architect（决策与内容）· builder（移动与索引同步）
