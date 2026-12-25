# ADR-X 存量重整 — Tier 2 第二批（ADR-X.6 / X.7 / X.8 取代横幅）双审记录

- 对象：`docs/adr/ADR-X.6-transaction-integration.md` · `docs/adr/ADR-X.7-transaction-handling.md` · `docs/adr/ADR-X.8-fragment-handling.md`（Tier 2 · 部分取代横幅 · ADR-GOV-01 D3 / V-GOV-5）
- 日期：2026-12-25
- 依据：`docs/adr/ADR-GOV-01-adr-factual-revision-policy.md` D0 / D3 / D5 / D7 / V-GOV-5 · `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` §关联（`:283-291` 取代表 + 关系条）· `docs/adr/README.md` §6.1
- 登记表：`.rddf/reviews/adr-x-stocktaking-path-registry.tsv`（73 处：活指针 51 / 历史引文 12 / 豁免 9 / 改名记录 1）
- 前序：Tier 2 小样 `ADR-X.1`（commit `d7bafa71`）已双审通过；本批为其同模式第二批

## 改动（diff · 3 files · 纯新增 16 行 · +16/-0）

- 三份 ADR 顶部元数据块之后（`---` 之前）各新增**四字段结构化取代横幅**：`Superseded-By` / `Scope` / `Remaining-Active` / `Evidence`。
- `ADR-X.6` 新增 `## 修订记录` 段（Tier 2 条目）；`ADR-X.7` 在既有 `## 修订记录` 段追加 1 条（Tier 1a 条目在上）；`ADR-X.8` 新增 `## 修订记录` 段（Tier 2 条目）。
- 既有正文与既有 `## Status Update` 原文**零改动**（SU 永久 append-only）。
- 落点适配：三份 ADR 均为旧式结构（顶部 `> **版本**/**日期**/**状态**/**影响**` 元数据块 + `---`，无 `## Metadata` / `## Context` 段）⇒ 横幅置于元数据块之后（与 `ADR-X.1` 小样同处置）。

| ADR | `Superseded-By` | `Scope`（逐条） | `Remaining-Active` 要点 |
|---|---|---|---|
| `X.6` | `ADR-X.20` D2/D4（`TransactionTracker` 唯一真源 + `TxnBlock` 唯一线上投影） | §1「核心决策」中 SU 点名**三项**：① 存储位置 ② 回退 ③ 完整上下文 | §2 的 `TransactionContextExt` 结构与 `get_group_key()` 实现（历史记录）· §4.4 子交易线程安全计数器（子事务 id 旧契约退役，⛔ 裁决主体见 `ADR-X.7` 2026-12-16 SU，**不属本横幅取代范围**）· 其余内容 |
| `X.7` | `ADR-X.20` D2（全局 `handle` 唯一真源）+ 本 ADR 2026-12-16 SU（B 空间退役） | **仅** §2.2 的 `g_sub_tid{20000}` 子事务 id 身份空间（§7 对照表随之历史化） | §1 的**交易生命周期钩子分层原则**（钩子归 `SimObject` 派生类而非基类）仍有效 —— ⛔ **不属 `ADR-X.20` 取代范围**（归 `ADR-X.19`）；⚠ `TLMModule` 载体及钩子 API 已由 `ADR-X.19` A2 整体删除、当前无载体 |
| `X.8` | `ADR-X.20` D9（Fragment 层级归属） | §3 标识设计的**载体位置**（Bundle 侧 `parent_id`/`fragment_id`/`fragment_total` 退役 ⇒ 改名 `sibling_*`） | §3 的**标识设计语义**（三字段 + 四谓词在事务层有效，⛔ 不得再从 Bundle 字段推导）· §3.2 示例 · §8 Q5 · §4 的「**不复活 `FragmentBuffer`**」**负向约束**（删除主体归 `ADR-X.19` A2 · ⛔ **不属** D9 取代范围） |

## oracle（审查模式 · 其他审查 · 2 轮）

### 第 1 轮 —— `判定: REJECT`（3 项 finding）

1. **高影响** —— `X.8` 的 `Scope` 把「不复活 `FragmentBuffer`」归入 `ADR-X.20` D9 取代范围 ⇒ **归因越界**：`ADR-X.20` 的取代表（`:289`）只列 §3 标识设计的载体位置，「不复活 `FragmentBuffer`」列在**关系（非取代）**条（`:291`）；实际删除主体是 `ADR-X.19`（归档件 `:10` + `X.8` 2026-12-16 SU）。
2. **中等** —— `X.7` 的 `Remaining-Active` 可被误读为「钩子 API 仍存续」⇒ `ADR-X.19` 已整体删除钩子 API，保留的只是分层原则。
3. **低** —— `X.8` 修订记录 Evidence 的「2026-12-01 SU」不唯一（该文件同日两条 SU）。

### 处置（逐条）

1. `X.8` 的 `Scope` **收窄为仅** §3 标识设计的载体位置；「不复活 `FragmentBuffer`」移出 `Scope`，改写为 `Remaining-Active` 的**负向约束** + 显式标注删除主体归 `ADR-X.19` A2 + 「⛔ **不属**本横幅的 D9 取代范围」；`Evidence` 增补 2026-12-16 SU；修订记录**镜像同一口径**。
2. `X.7`（横幅 + 修订记录）改为「**分层原则**（钩子归 `SimObject` 派生类而非基类）仍有效 —— ⛔ 不属 `ADR-X.20` 取代范围（归 `ADR-X.19`）；⚠ `TLMModule` 载体及钩子 API 已由 `ADR-X.19` A2 整体删除、当前无载体」。
3. `X.8` Evidence 补为「2026-12-01 SU（**与 `ADR-X.20` 的口径对齐**）」，与同日「机械重组的复议」区分。

### 第 2 轮（复审 · 仅验闭合）—— `判定: APPROVE`

- Finding 1 **已闭合**（`X.8:9` Scope 仅剩 §3 载体位置 + `:638` 修订记录镜像）；Finding 2 **已闭合**（`X.7:8` + `:396` 一致）；Finding 3 **已闭合**（`X.8:638` 证据具体化，与 `:627-628` 两条同日 SU 可区分）。
- 第 1 轮已通过部分（`X.6` 三项 Scope / `X.7` 归属 / `X.8` §3 标识语义归入 Remaining-Active / 三份横幅落点与四字段齐备）**未重审**。

## critic（profile: arch）—— `APPROVE` · 0 BLOCKER · `mergeable: yes` · `scope_exceeded: true`

- 三份横幅的四字段与 `ADR-GOV-01` D3 首版范围清单（`:59-63`）、`ADR-X.20` §关联取代表（`:286-291`）、各自既有 SU **逐项一致**，**无多标 / 漏标 / 归因错误**。
- 纯新增（+16/-0），既有正文与既有 SU 原文零改动；每条 `Scope` 项均可追溯至一份已批准 SU ⇒「决策语义零变」成立（D0 口径）。
- D5 必填字段（Tier / base commit / 依据 / 旧→新摘要 / 审查报告 / 语义基线声明）**全部在位**。
- SHOULD_FIX（超范围 · backlog · **不触发本轮返工**）：工作树中 `ADR-X.20` 的在途修改不在本批 `diff_or_paths` 内 —— 其 D7「冻结范围」路径更正命中 `ADR-GOV-01` D2 禁区（**冻结清单** ⇒ 须双审 + 跑 consumer），V-25 `Verification` 判据文本改写命中 D2 禁区（`Verification`）且属 D3(b) consolidation ⇒ Tier 2 双审。⇒ **该批按独立批次另行定级与复审，⛔ 不随本批合入**。
- NIT：`ADR-X.7:396` 的 base commit `d53690a9` 非该文件紧邻前驱（`a2a7a2cb` Tier 1a 批次曾改该文件）。**不处置**：全仓 ADR-X 修订记录的 base commit 统一取 `ADR-GOV-01` 落地 commit（规则基线），本批沿用既有约定以保持一致；「base = 紧邻前驱」口径调整 ⛔ 不在本批范围。

## 机械检查

- `scripts/test/docs_adr_revision_check.sh` → ✓ **24 份 ADR-X* · 0 违规**（横幅三字段存在 + 未落 `## Status` 段）。
- `scripts/test/docs_adr_revision_check.sh --self-test` → ✓ **12/12**（含 `banner-bold-fields` / `banner-missing-evidence` / `banner-inside-status` / `banner-prose-mention` 4 条新增 fixture）。
- `python3 scripts/docs/gen_adr_index.py --check` → rc=0 · `scripts/test/docs_adr_index_check.sh` → ✓（63 份）。
- `scripts/test/docs_sync_check.sh --strict` → ✓ · `python3 scripts/test/agents_md_lint.py --all --strict` → ✓。
- consumer 面：`ADR-X.*` **不在** `scripts/test/cep_doc_ref_check.sh` 扫描集（该闸只扫 ADR-CEP-*/ADR-DGPU-* 等注册文件）⇒ 横幅新增不引入 doc-ref 破坏面。

## 状态

oracle 第 1 轮 REJECT（3 finding）→ 逐条处置 → 第 2 轮 APPROVE；critic APPROVE（0 BLOCKER）⇒ **本批 3 份 ADR 的 Tier 2 取代横幅通过**（V-GOV-5 的 `X.6`/`X.7`/`X.8` 部分完成；`X.1` 小样已完成 ⇒ **V-GOV-5 全批完成**）。

**未随本批落定**：工作树中 `ADR-X.20` 在途批次（Decision/Verification 段 9 处旧路径 + SU 决策口径回写）须按 Tier 2 独立双审 + 跑对应 consumer 后另行提交。
