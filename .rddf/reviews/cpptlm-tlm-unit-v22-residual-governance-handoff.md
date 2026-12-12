# 交接包 — `cpptlm-tlm-unit-v22-residual-governance`（③ 的 AC-2 / AC-7 / AC-9 交付面）

> **用途**：③ 的交接包（AC-9 路径钉死）—— 承载 **AC-2 的「逐项相等」结论 + 可复算 recipe + 基线快照**、**AC-7 的 handoff 侧更正块**，并给出 AC 逐条的证据命令、等级与责任人。
> **日期**：2026-12-13 · **编写**：builder（planner 的 waiver 与更正块已落盘，本包只做交接面）
> **上游**：`.rddf/improvement-approved.md`「AC-2 waiver 记录」（user 授权日 2026-12-11 / 代签落盘 2026-12-12）· `ADR-X.22` 2026-12-11/12/13 SU · `.rddf/improvements/cpptlm-tlm-unit-v22-residual-governance.md`。

## 0. AC-2 · 基线快照与「逐项相等」结论（本包承载）

**基线**：`git show bcbe13a4:openspec/specs/tlm-unit-assembly-surface/spec.md`（`bcbe13a4` = 归档提交 `7d35b8b8` 的**父提交** = 归档前树）。

| 范围 | 基线 issue 数 | 当前 issue 数 | 逐项相等（规范化 + 排序后 diff） |
|---|---|---|---|
| **全仓** `--specs --strict --json` | **118** | **118** | ✅ **相等** |
| **本 spec**（`tlm-unit-assembly-surface`） | **1** | **1** | ✅ **相等**（唯一 = Purpose 段占位句 WARNING） |

**本 spec 的规范化 issue 快照（基线 ≡ 当前）**：

```json
[
  {
    "level": "WARNING",
    "message": "Purpose section is still a placeholder rather than a Purpose anyone wrote ... Replace it with what this capability is for, editing the main spec ...",
    "path": "overview",
    "spec": "tlm-unit-assembly-surface"
  }
]
```

**可复算 recipe**（第三方可独立复算；⛔ 不含 `line` 字段，避免行号漂移污染 diff）：

```bash
# 1) 重建归档前树
git worktree add --detach /tmp/base-wt bcbe13a4
# 2) 两侧各取 issue 集合（rc=1 是既有状态，非失败）
( cd /tmp/base-wt && openspec validate --specs --strict --json > base.json )   # rc=1
openspec validate --specs --strict --json > cur.json                          # rc=1
# 3) 规范化（键 = spec/level/path/message）后排序 ⇒ 逐项 diff
#    本 spec：1 vs 1；全仓：118 vs 118
# 4) 清理
git worktree remove /tmp/base-wt
```

⚠️ **「不可能现取快照」**：归档已于 2026-12-10 完成 ⇒ 快照只能按上述 recipe **重建**（⛔ 不能声称「现在取归档前树」）。

## 1. AC-7 · 更正块（handoff 侧，文件末尾追加）

> **更正块（2026-12-13 · builder · 纯追加，⛔ 不改本包历史正文）**
>
> **时序表达更正**：本 change 及其交接材料中的「**归档前置**」表述应读作「**先归档、后裁定**」——即 `cpptlm-tlm-unit-assembly-v22-closeout` 于 2026-12-10 归档**先于** `ADR-X.22` 的 AC-2 判据形式裁定（2026-12-11 user 授权 / 2026-12-12 代签落盘）。理由：`openspec validate --specs --strict` 的仓级基线只能在归档后按 `bcbe13a4` 重建 ⇒ 判据的**依据**（issue 集合相等）在归档后才可复算。
>
> **范围**：本条只更正**时序读法**，不改判据内容、不改历史正文；对应 improvement 侧的同款更正块已在 `cpptlm-tlm-unit-assembly-v22-closeout.md` 末尾追加（planner，2026-12-12）。

## 2. AC 逐条 · 证据命令 → 等级 → 责任人

| AC | 判据（要点） | 证据命令 / 载体 | 等级 | 责任人 | 状态 |
|---|---|---|---|---|---|
| **AC-1** | AC-2 waiver 获 user 授权（四字段） | `.rddf/improvement-approved.md`「AC-2 waiver 记录」（授权人 / 日期 / 形式 / 三条口径） | ✅ 决定性 | user → planner 代签 | ✅ 闭合 |
| **AC-2** | 基线快照 + recipe + 逐项相等 **入交接包** | 本文件 §0（118/118 · 1/1 · recipe · 快照） | ✅ | **builder（本包）** | ✅ **闭合（2026-12-13）** |
| **AC-3** | waiver 与已判 passed 的 verdict 对账 | `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-assembly-v22-closeout.json`（`verification_state: passed` / `failed_acs: []`） | ✅ | planner | ✅ 闭合（2026-12-12） |
| **AC-4** | 具名载体已立项登记 + 范围已定 | `.rddf/improvements/cpptlm-module-group-instance-registry-fix.md`（7 AC）+ `.rddf/improvement-suggestions.md` 登记行 | ✅ | planner | ✅ 闭合（2026-12-12） |
| **AC-5** | 本 spec 自身 strict-valid | `openspec validate tlm-unit-assembly-surface --strict`（当前 rc=1，唯一 issue = Purpose 占位） | ❌ | planner / builder（`cpptlm-spec-purpose-*` 轨） | ❌ **未闭合**（不在本 waiver 覆盖范围） |
| **AC-6** | 既有 failed spec 不作为本 ADR 前置 | 全仓 58 条 failed 归既有轨；本 ADR 只对账本 spec + 全仓集合相等 | ✅ | planner | ✅ 闭合 |
| **AC-7** | 表述更正块（improvement + handoff 两处） | improvement 末尾（planner 2026-12-12）+ 本文件 §1（builder 2026-12-13） | ✅ | planner + **builder（本包）** | ✅ **闭合（2026-12-13）** |
| **AC-8** | #16 / NIT-2 记录的载体 | `.rddf/reviews/ADR-X.22.md:206` §5 第 16 项（带「仅记录」标注） | ✅ | planner | ✅ 闭合（2026-12-12） |
| **AC-9** | 交接包（路径钉死 + 责任人） | **本文件** | ✅ | **builder（本包）** | ✅ **闭合（2026-12-13）** |

## 3. 责任人映射（与 ③ 的「## 责任人映射」段对齐）

| 事项 | 责任人 | 状态 |
|---|---|---|
| AC-2 基线快照 + 逐项相等 | planner（recipe/快照）+ **builder（入交接包）** | ✅ |
| AC-5 本 spec Purpose 归零 | planner / builder（`cpptlm-spec-purpose-*` 轨） | ❌ 未开工 |
| AC-7 表述更正块 | planner（improvement）+ **builder（handoff）** | ✅ |
| AC-9 交接包 | **builder（本文件）** | ✅ |

## 4. 交办（本包确认的开放项）

| # | 事项 | 承接方 | 落点 |
|---|---|---|---|
| 1 | AC-5：本 spec 的 Purpose 占位归零（⇒ `--specs --strict` 本 spec rc=0） | planner / builder | `cpptlm-spec-purpose-*` 轨 |
| 2 | `ADR-X.22` 转 Accepted 的 user 裁决 + 门槛口径（「具名载体立项 vs 实现」） | user / planner | `.rddf/improvement-approved.md` / `ADR-X.22` SU |
| 3 | 具名载体 B 的立项与实施 | planner / builder | `openspec/changes/` + `ADR-X.24`（Proposed） |
